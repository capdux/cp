// Type definitions for CP

export enum ValueTag {
    Null,
    Bool,
    Int,
    Float,
    Str,
    List,
    Map
}

export class MapEntry {
    key: []u8,
    value: Value,
}

export class Value {
    tag: ValueTag,
    boolVal: bool,
    intVal: i64,
    floatVal: f64,
    strVal: []u8,
    listVal: std.ArrayListUnmanaged(Value),
    mapVal: std.ArrayListUnmanaged(MapEntry),
    fn makeNull(): Value;
    fn makeBool(b: bool): Value;
    fn makeInt(n: i64): Value;
    fn makeFloat(f: f64): Value;
    fn makeStr(allocator: std.mem.Allocator, s: &[]u8): !Value;
    fn makeList(): Value;
    fn makeMap(): Value;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Value;
    fn isNull(): bool;
    fn isNumber(): bool;
    fn isString(): bool;
    fn isBool(): bool;
    fn isList(): bool;
    fn isMap(): bool;
    fn isTruthy(): bool;
    fn asFloat(): f64?;
    fn asInt(): i64?;
    fn asStr(): (&[]u8)?;
    fn listPush(_: auto, allocator: std.mem.Allocator, val: Value): !void;
    fn listLen(): usize;
    fn mapGet(key: &[]u8): Value?;
    fn mapGetPtr(_: auto, key: &[]u8): (&mut Value)?;
    fn mapHas(key: &[]u8): bool;
    fn mapSet(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: Value): !void;
    fn mapRemove(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
    fn eql(other: Value): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn writeString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export class PropertyMap {
    entries: std.ArrayListUnmanaged(MapEntry),
    fn init(): PropertyMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !PropertyMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn has(key: &[]u8): bool;
    fn get(key: &[]u8): Value?;
    fn getStr(key: &[]u8): (&[]u8)?;
    fn getFloat(key: &[]u8): f64?;
    fn getInt(key: &[]u8): i64?;
    fn getBool(key: &[]u8): bool?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: Value): !void;
    fn setStr(_: auto, allocator: std.mem.Allocator, key: &[]u8, s: &[]u8): !void;
    fn setFloat(_: auto, allocator: std.mem.Allocator, key: &[]u8, f: f64): !void;
    fn setInt(_: auto, allocator: std.mem.Allocator, key: &[]u8, n: i64): !void;
    fn setBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, b: bool): !void;
    fn remove(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn mergeFrom(_: auto, allocator: std.mem.Allocator, other: PropertyMap): !void;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn trimAscii(s: &[]u8): &[]u8;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn camelToDash(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn dashToCamel(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn parseFloatLoose(raw: &[]u8): f64?;
export fn parseIntLoose(raw: &[]u8): i64?;
export fn compareValues(a: Value, b: Value): i32;
export fn clampF64(val: f64, lo: f64, hi: f64): f64;
export fn lerpF64(a: f64, b: f64, t: f64): f64;
export fn absF64(x: f64): f64;
export fn isFiniteF64(x: f64): bool;
export fn approxEqF64(a: f64, b: f64, eps: f64): bool;
export class Rng {
    state: u64,
    fn init(seed: u64): Rng;
    fn nextU64(_: auto): u64;
    fn nextF64(_: auto): f64;
    fn nextRangeF64(_: auto, lo: f64, hi: f64): f64;
    fn nextUsize(_: auto, bound: usize): usize;
    fn shuffleUsize(_: auto, items: []usize);
}

export class IdGenerator {
    counter: u64,
    fn init(): IdGenerator;
    fn next(_: auto, allocator: std.mem.Allocator, prefix: &[]u8): ![]u8;
}

export class IndexedKey {
    index: usize,
    key: f64,
}

export fn sortIndexedKeysAsc(items: []IndexedKey);
export fn sortIndexedKeysDesc(items: []IndexedKey);
export fn sortUsizeAsc(items: []usize);
export fn sortF64Asc(items: []f64);
export fn medianF64(allocator: std.mem.Allocator, values: &[]f64): !f64;
export class DisjointSet {
    parent: []usize,
    rank: []u32,
    fn init(allocator: std.mem.Allocator, n: usize): !DisjointSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn find(_: auto, x: usize): usize;
    fn unite(_: auto, a: usize, b: usize): bool;
    fn connected(_: auto, a: usize, b: usize): bool;
}

export class StringSet {
    items: std.ArrayListUnmanaged([]u8),
    fn init(): StringSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !StringSet;
    fn has(s: &[]u8): bool;
    fn add(_: auto, allocator: std.mem.Allocator, s: &[]u8): !bool;
    fn remove(_: auto, allocator: std.mem.Allocator, s: &[]u8): bool;
    fn toggle(_: auto, allocator: std.mem.Allocator, s: &[]u8): !bool;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn join(allocator: std.mem.Allocator, sep: &[]u8): ![]u8;
}

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
    fn zero(): Point;
    fn add(other: Point): Point;
    fn sub(other: Point): Point;
    fn scale(s: f64): Point;
    fn dot(other: Point): f64;
    fn cross(other: Point): f64;
    fn lengthSq(): f64;
    fn length(): f64;
    fn normalize(): Point;
    fn perp(): Point;
    fn rotate(rad: f64): Point;
    fn distTo(other: Point): f64;
    fn sqDistTo(other: Point): f64;
    fn isFinite(): bool;
    fn eqlApprox(other: Point, eps: f64): bool;
}

export class BoundingBox {
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    w: f64,
    h: f64,
    fn empty(): BoundingBox;
    fn fromCoords(x1: f64, y1: f64, x2: f64, y2: f64): BoundingBox;
    fn fromXYWH(x1: f64, y1: f64, w: f64, h: f64): BoundingBox;
    fn fromCenter(cx: f64, cy: f64, w: f64, h: f64): BoundingBox;
    fn isEmpty(): bool;
    fn center(): Point;
    fn area(): f64;
    fn syncWH(_: auto);
    fn includePoint(_: auto, x: f64, y: f64);
    fn includeBox(_: auto, other: BoundingBox);
    fn expand(_: auto, pad: f64);
    fn expandSides(_: auto, top: f64, right: f64, bottom: f64, left: f64);
    fn shift(_: auto, dx: f64, dy: f64);
    fn containsPoint(x: f64, y: f64): bool;
    fn intersects(other: BoundingBox): bool;
    fn containsBox(inner: BoundingBox): bool;
    fn rounded(): BoundingBox;
}

export class Matrix2D {
    a: f64,
    b: f64,
    c: f64,
    d: f64,
    e: f64,
    f: f64,
    fn identity(): Matrix2D;
    fn translation(tx: f64, ty: f64): Matrix2D;
    fn scaling(sx: f64, sy: f64): Matrix2D;
    fn rotation(rad: f64): Matrix2D;
    fn multiply(other: Matrix2D): Matrix2D;
    fn apply(p: Point): Point;
    fn determinant(): f64;
    fn invert(): Matrix2D?;
}

export fn signum(x: f64): f64;
export fn log2(x: f64): f64;
export fn sqdist(x1: f64, y1: f64, x2: f64, y2: f64): f64;
export fn dist(x1: f64, y1: f64, x2: f64, y2: f64): f64;
export fn areCoincident(p1: Point, p2: Point): bool;
export fn angleBetween(x1: f64, y1: f64, x2: f64, y2: f64): f64;
export fn degToRad(deg: f64): f64;
export fn radToDeg(rad: f64): f64;
export fn roundTo(val: f64, decimals: u32): f64;
export fn modelToRenderedPosition(p: Point, zoom: f64, pan: Point): Point;
export fn renderedToModelPosition(p: Point, zoom: f64, pan: Point): Point;
export fn qbezierAt(p0: f64, p1: f64, p2: f64, t: f64): f64;
export fn qbezierPtAt(p0: Point, p1: Point, p2: Point, t: f64): Point;
export fn qbezierTangentAt(p0: Point, p1: Point, p2: Point, t: f64): Point;
export fn qbezierLength(p0: Point, p1: Point, p2: Point, steps: usize): f64;
export fn qbezierBoundingBox(p0: Point, p1: Point, p2: Point): BoundingBox;
export fn cbezierAt(p0: f64, p1: f64, p2: f64, p3: f64, t: f64): f64;
export fn cbezierPtAt(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point;
export fn cbezierTangentAt(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point;
export fn cbezierLength(p0: Point, p1: Point, p2: Point, p3: Point, steps: usize): f64;
export class SegmentProjection {
    point: Point,
    t: f64,
    distSq: f64,
}

export fn projectPointOntoSegment(p: Point, a: Point, b: Point): SegmentProjection;
export fn distToSegment(p: Point, a: Point, b: Point): f64;
export fn sqdistToQuadraticBezier(p: Point, p0: Point, p1: Point, p2: Point): f64;
export fn finiteLinesIntersect(x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, x4: f64, y4: f64, infiniteLines: bool): Point?;
export fn checkSegmentsIntersect(p1: Point, p2: Point, p3: Point, p4: Point): bool;
export fn lineToRayIntersection(x1: f64, y1: f64, x2: f64, y2: f64, rx: f64, ry: f64, dx: f64, dy: f64): Point?;
export fn pointInsidePolygonPoints(x: f64, y: f64, pts: &[]Point): bool;
export fn pointInsideNormalizedPolygon(x: f64, y: f64, normPts: &[]Point, cx: f64, cy: f64, w: f64, h: f64, padding: f64): bool;
export fn intersectLineEllipse(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64): Point;
export fn intersectLineCircle(x: f64, y: f64, cx: f64, cy: f64, r: f64): Point;
export fn intersectLineRectangle(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64): Point;
export fn intersectLineRoundRectangle(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, rIn: f64, padding: f64): Point;
export fn intersectLinePolygon(x: f64, y: f64, cx: f64, cy: f64, pts: &[]Point): Point;
export fn intersectLineNormalizedPolygon(x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, normPts: &[]Point, padding: f64): Point;
export fn expandPolygon(allocator: std.mem.Allocator, pts: &[]Point, pad: f64): ![]Point;
export fn convexHull(allocator: std.mem.Allocator, input: &[]Point): ![]Point;
export fn polygonSignedArea(pts: &[]Point): f64;
export fn polygonCentroid(pts: &[]Point): Point;
export class RgbColor {
    r: u8,
    g: u8,
    b: u8,
    fn init(r: u8, g: u8, b: u8): RgbColor;
    fn eql(other: RgbColor): bool;
    fn toRgba(a: f64): RgbaColor;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
    fn toRgbString(allocator: std.mem.Allocator): ![]u8;
    fn luminance(): f64;
}

export class RgbaColor {
    r: u8,
    g: u8,
    b: u8,
    a: f64,
    fn init(r: u8, g: u8, b: u8, a: f64): RgbaColor;
    fn toRgb(): RgbColor;
    fn eql(other: RgbaColor): bool;
    fn toCssString(allocator: std.mem.Allocator): ![]u8;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class HslColor {
    h: f64,
    s: f64,
    l: f64,
    a: f64,
}

export class NamedColorEntry {
    name: &[]u8,
    r: u8,
    g: u8,
    b: u8,
}

export fn lookupNamedColor(name: &[]u8): RgbColor?;
export fn parseHexColor(raw: &[]u8): RgbaColor?;
export fn hslToRgba(hsl: HslColor): RgbaColor;
export fn rgbaToHsl(c: RgbaColor): HslColor;
export fn parseColor(allocator: std.mem.Allocator, raw: &[]u8): RgbaColor?;
export fn lerpColor(a: RgbaColor, b: RgbaColor, tIn: f64): RgbaColor;
export fn blendOver(fg: RgbaColor, bg: RgbaColor): RgbaColor;
export fn contrastRatio(a: RgbColor, b: RgbColor): f64;
export fn hashInt(num: u32, seed: u32): u32;
export fn hashIntsArray(ints: &[]u32): u32;
export fn hashF64(val: f64, seed: u32): u32;
export fn hashString(s: &[]u8, seed: u32): u32;
export fn fnv1a32(data: &[]u8): u32;
export fn fnv1a64(data: &[]u8): u64;
export fn djb2(data: &[]u8): u32;
export fn murmur3_32(data: &[]u8, seed: u32): u32;
export fn combineHash64(a: u64, b: u64): u64;
export fn combineHash32(a: u32, b: u32): u32;
export fn hashUndirectedPair(a: usize, b: usize): u64;
export fn hashDirectedPair(src: usize, tgt: usize): u64;
export fn hashGridCell(cx: i32, cy: i32): u64;
export class UsizeHashSet {
    keys: []usize,
    states: []u8,
    count: usize,
    used: usize,
    fn init(): UsizeHashSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn grow(_: auto, allocator: std.mem.Allocator, newCapIn: usize): !void;
    fn contains(key: usize): bool;
    fn insert(_: auto, allocator: std.mem.Allocator, key: usize): !bool;
    fn remove(_: auto, key: usize): bool;
}

export class StringIndexMap {
    keys: []&[]u8,
    vals: []usize,
    hashes: []u64,
    states: []u8,
    count: usize,
    used: usize,
    fn init(): StringIndexMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn grow(_: auto, allocator: std.mem.Allocator, newCapIn: usize): !void;
    fn get(key: &[]u8): usize?;
    fn put(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: usize): !void;
    fn remove(_: auto, key: &[]u8): bool;
}

export class HeapItem {
    id: usize,
    priority: f64,
    tieBreaker: usize,
}

export class BinaryMinHeap {
    nodes: std.ArrayListUnmanaged(HeapItem),
    fn init(): BinaryMinHeap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn peek(): HeapItem?;
    fn lessThan(a: HeapItem, b: HeapItem): bool;
    fn push(_: auto, allocator: std.mem.Allocator, item: HeapItem): !void;
    fn pop(_: auto): HeapItem?;
    fn replace(_: auto, item: HeapItem): HeapItem?;
    fn pushPop(_: auto, item: HeapItem): HeapItem;
    fn heapify(_: auto);
    fn updatePriority(_: auto, id: usize, newPriority: f64): bool;
    fn siftDown(_: auto, startPos: usize, posIn: usize);
    fn siftUp(_: auto, posIn: usize);
}

export class BinaryMaxHeap {
    nodes: std.ArrayListUnmanaged(HeapItem),
    fn init(): BinaryMaxHeap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn peek(): HeapItem?;
    fn greaterThan(a: HeapItem, b: HeapItem): bool;
    fn push(_: auto, allocator: std.mem.Allocator, item: HeapItem): !void;
    fn pop(_: auto): HeapItem?;
}

export class IndexedMinHeap {
    heap: []usize,
    pos: []usize,
    keys: []f64,
    size: usize,
    capacity: usize,
    fn init(allocator: std.mem.Allocator, capacity: usize): !IndexedMinHeap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEmpty(): bool;
    fn len(): usize;
    fn contains(id: usize): bool;
    fn keyOf(id: usize): f64;
    fn peekId(): usize?;
    fn swapAt(_: auto, i: usize, j: usize);
    fn siftUp(_: auto, idxIn: usize);
    fn siftDown(_: auto, idxIn: usize);
    fn pushOrUpdate(_: auto, id: usize, key: f64);
    fn decreaseKey(_: auto, id: usize, newKey: f64);
    fn pop(_: auto): HeapItem?;
    fn remove(_: auto, id: usize): bool;
}

export enum EventType {
    Custom,
    MouseDown,
    MouseUp,
    Click,
    MouseOver,
    MouseOut,
    MouseMove,
    TouchStart,
    TouchMove,
    TouchEnd,
    TapStart,
    VMouseDown,
    TapDrag,
    VMouseMove,
    TapDragOver,
    TapDragOut,
    TapEnd,
    VMouseUp,
    Tap,
    VClick,
    DblTap,
    DblClick,
    TapHold,
    CxTapStart,
    CxTapEnd,
    CxTap,
    CxDrag,
    BoxStart,
    BoxEnd,
    BoxSelect,
    Box,
    Add,
    Remove,
    Move,
    Select,
    Unselect,
    TapSelect,
    TapUnselect,
    Lock,
    Unlock,
    GrabOn,
    Grab,
    Drag,
    FreeOn,
    Free,
    DragFreeOn,
    DragFree,
    Position,
    Bounds,
    Data,
    Scratch,
    Style,
    Background,
    LayoutStart,
    LayoutReady,
    LayoutStop,
    Ready,
    Destroy,
    Render,
    Pan,
    Zoom,
    PinchStart,
    PinchEnd,
    Viewport,
    Resize,
    ScrollZoom
}

export fn eventTypeToName(t: EventType): &[]u8;
export fn eventNameToType(name: &[]u8): EventType;
export class CytoscapeEvent {
    eventType: EventType,
    typeName: &[]u8,
    namespace: &[]u8,
    targetElementIdx: usize?,
    timeStamp: i64,
    position: Point?,
    renderedPosition: Point?,
    defaultPrevented: bool,
    propagationStopped: bool,
    immediatePropagationStopped: bool,
    bubbles: bool,
    extra: PropertyMap,
    fn init(typeName: &[]u8): CytoscapeEvent;
    fn initForElement(typeName: &[]u8, elemIdx: usize): CytoscapeEvent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn preventDefault(_: auto);
    fn isDefaultPrevented(): bool;
    fn stopPropagation(_: auto);
    fn isPropagationStopped(): bool;
    fn stopImmediatePropagation(_: auto);
    fn isImmediatePropagationStopped(): bool;
    fn isCoreTarget(): bool;
    fn setExtra(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: Value): !void;
    fn getExtra(key: &[]u8): Value?;
}

export class EventRecord {
    typeName: []u8,
    namespace: []u8,
    targetElementIdx: usize?,
    timeStamp: i64,
}

export class EventLog {
    records: std.ArrayListUnmanaged(EventRecord),
    fn init(): EventLog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, ev: CytoscapeEvent): !void;
    fn countByType(typeName: &[]u8): usize;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class ListenerEntry {
    id: u64,
    eventName: []u8,
    namespace: []u8,
    selector: []u8,
    callback: EventCallback?,
    context: usize,
    once: bool,
    firedCount: usize,
    active: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedEventSpec {
    eventName: &[]u8,
    namespace: &[]u8,
}

export fn parseEventSpec(spec: &[]u8): ParsedEventSpec;
export class CyEventEmitter {
    listeners: std.ArrayListUnmanaged(ListenerEntry),
    nextListenerId: u64,
    recordEvents: bool,
    log: EventLog,
    fn init(): CyEventEmitter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn on(_: auto, allocator: std.mem.Allocator, eventsStr: &[]u8, selector: &[]u8, callback: EventCallback?, context: usize): !u64;
    fn one(_: auto, allocator: std.mem.Allocator, eventsStr: &[]u8, selector: &[]u8, callback: EventCallback?, context: usize): !u64;
    fn addListenerInternal(_: auto, allocator: std.mem.Allocator, eventsStr: &[]u8, selector: &[]u8, callback: EventCallback?, context: usize, once: bool): !u64;
    fn off(_: auto, allocator: std.mem.Allocator, eventsStr: &[]u8, selector: &[]u8): !usize;
    fn removeById(_: auto, allocator: std.mem.Allocator, id: u64): bool;
    fn removeAllListeners(_: auto, allocator: std.mem.Allocator);
    fn emit(_: auto, allocator: std.mem.Allocator, ev: &mut CytoscapeEvent): !usize;
    fn emitSimple(_: auto, allocator: std.mem.Allocator, eventSpec: &[]u8): !usize;
    fn listenerCount(eventName: &[]u8): usize;
}

export enum EasingKind {
    Linear,
    Ease,
    EaseIn,
    EaseOut,
    EaseInOut,
    EaseInSine,
    EaseOutSine,
    EaseInOutSine,
    EaseInQuad,
    EaseOutQuad,
    EaseInOutQuad,
    EaseInCubic,
    EaseOutCubic,
    EaseInOutCubic,
    EaseInQuart,
    EaseOutQuart,
    EaseInOutQuart,
    EaseInQuint,
    EaseOutQuint,
    EaseInOutQuint,
    EaseInExpo,
    EaseOutExpo,
    EaseInOutExpo,
    EaseInCirc,
    EaseOutCirc,
    EaseInOutCirc,
    CubicBezier,
    Spring
}

export class CubicBezierEasing {
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    fn init(x1: f64, y1: f64, x2: f64, y2: f64): CubicBezierEasing;
    fn coeffA(a1: f64, a2: f64): f64;
    fn coeffB(a1: f64, a2: f64): f64;
    fn coeffC(a1: f64): f64;
    fn calcBezier(t: f64, a1: f64, a2: f64): f64;
    fn getSlope(t: f64, a1: f64, a2: f64): f64;
    fn getTForX(x: f64): f64;
    fn eval(x: f64): f64;
}

export class SpringEasing {
    tension: f64,
    friction: f64,
    mass: f64,
    durationMs: f64,
    fn init(tension: f64, friction: f64, durationMs: f64): SpringEasing;
    fn eval(tIn: f64): f64;
}

export class EasingSpec {
    kind: EasingKind,
    bezier: CubicBezierEasing,
    spring: SpringEasing,
    fn linear(): EasingSpec;
    fn fromKind(k: EasingKind): EasingSpec;
    fn cubicBezier(x1: f64, y1: f64, x2: f64, y2: f64): EasingSpec;
    fn makeSpring(tension: f64, friction: f64, durationMs: f64): EasingSpec;
    fn eval(tIn: f64): f64;
}

export fn parseEasing(allocator: std.mem.Allocator, raw: &[]u8): EasingSpec;
export fn easeScalar(startVal: f64, endVal: f64, percent: f64, spec: EasingSpec): f64;
export fn easePoint(startPt: Point, endPt: Point, percent: f64, spec: EasingSpec): Point;
export fn easeColor(startColor: RgbaColor, endColor: RgbaColor, percent: f64, spec: EasingSpec): RgbaColor;
export enum AnimationStatus {
    Created,
    Playing,
    Paused,
    Completed,
    Stopped
}

export enum AnimationTargetKind {
    CoreViewport,
    Element
}

export class AnimationOptions {
    durationMs: f64,
    easing: EasingSpec,
    queue: bool,
    targetPosition: Point?,
    targetZoom: f64?,
    targetPan: Point?,
    targetOpacity: f64?,
    targetWidth: f64?,
    targetHeight: f64?,
}

export class Animation {
    id: u64,
    targetKind: AnimationTargetKind,
    targetElementIdx: usize?,
    status: AnimationStatus,
    options: AnimationOptions,
    startPosition: Point,
    currentPosition: Point,
    startZoom: f64,
    currentZoom: f64,
    startPan: Point,
    currentPan: Point,
    startOpacity: f64,
    currentOpacity: f64,
    elapsedMs: f64,
    progressVal: f64,
    reversed: bool,
    stepCount: usize,
    fn initElement(id: u64, elemIdx: usize, startPos: Point, opts: AnimationOptions): Animation;
    fn initViewport(id: u64, startZoom: f64, startPan: Point, opts: AnimationOptions): Animation;
    fn play(_: auto);
    fn pause(_: auto);
    fn stop(_: auto, jumpToEnd: bool);
    fn rewind(_: auto);
    fn reverse(_: auto);
    fn playing(): bool;
    fn completed(): bool;
    fn progress(): f64;
    fn setProgress(_: auto, p: f64);
    fn time(): f64;
    fn setTime(_: auto, ms: f64);
    fn applyProgress(_: auto, pIn: f64);
    fn step(_: auto, deltaMs: f64): bool;
}

export class AnimationManager {
    animations: std.ArrayListUnmanaged(Animation),
    nextId: u64,
    fn init(): AnimationManager;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueueElement(_: auto, allocator: std.mem.Allocator, elemIdx: usize, startPos: Point, opts: AnimationOptions): !u64;
    fn enqueueViewport(_: auto, allocator: std.mem.Allocator, startZoom: f64, startPan: Point, opts: AnimationOptions): !u64;
    fn getById(_: auto, id: u64): (&mut Animation)?;
    fn stepAll(_: auto, deltaMs: f64): usize;
    fn stopAll(_: auto, clearQueue: bool, jumpToEnd: bool);
    fn stopForElement(_: auto, elemIdx: usize, jumpToEnd: bool);
    fn isElementAnimated(elemIdx: usize): bool;
    fn activeCount(): usize;
    fn pruneFinished(_: auto);
}

export enum GroupFilter {
    Any,
    Node,
    Edge
}

export enum DataOp {
    Exists,
    NotExists,
    Truthy,
    Falsy,
    Eq,
    NotEq,
    Gt,
    Gte,
    Lt,
    Lte,
    Contains,
    NotContains,
    StartsWith,
    NotStartsWith,
    EndsWith,
    NotEndsWith
}

export enum StateKind {
    Selected,
    Unselected,
    Selectable,
    Unselectable,
    Locked,
    Unlocked,
    Grabbable,
    Ungrabbable,
    Grabbed,
    Free,
    Active,
    Inactive,
    Visible,
    Hidden,
    Displayed,
    Transparent,
    Parent,
    Childless,
    Child,
    Nonorphan,
    Orphan,
    Compound,
    Simple,
    Loop,
    Directed,
    Undirected,
    Animated,
    Unanimated,
    Inside,
    Removed,
    Pannable,
    Unpannable,
    Backgrounding,
    Nonbackgrounding,
    Touch
}

export enum Combinator {
    None,
    Child,
    Descendant
}

export class DataFilter {
    field: []u8,
    op: DataOp,
    value: Value,
    caseInsensitive: bool,
    isMetadata: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !DataFilter;
}

export class StateFilter {
    kind: StateKind,
    negated: bool,
}

export class ClassFilter {
    name: []u8,
    negated: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IdFilter {
    id: []u8,
    negated: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SimpleSelector {
    group: GroupFilter,
    isSubject: bool,
    ids: std.ArrayListUnmanaged(IdFilter),
    classes: std.ArrayListUnmanaged(ClassFilter),
    states: std.ArrayListUnmanaged(StateFilter),
    dataFilters: std.ArrayListUnmanaged(DataFilter),
    fn init(): SimpleSelector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEmpty(): bool;
    fn specificity(): u32;
}

export class CompoundSelector {
    segments: std.ArrayListUnmanaged(SimpleSelector),
    combinators: std.ArrayListUnmanaged(Combinator),
    subjectIndex: usize,
    fn init(): CompoundSelector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn specificity(): u32;
}

export class Selector {
    raw: []u8,
    compounds: std.ArrayListUnmanaged(CompoundSelector),
    isUniversal: bool,
    isInvalid: bool,
    fn init(): Selector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn specificity(): u32;
    fn text(): &[]u8;
}

export fn parseSelector(allocator: std.mem.Allocator, raw: &[]u8): !Selector;
export fn matchesState(store: &GraphStore, elem: &Element, kind: StateKind): bool;
export fn matchesDataFilter(store: &GraphStore, elem: &Element, df: &DataFilter): bool;
export fn matchesSimpleSelector(store: &GraphStore, elem: &Element, seg: &SimpleSelector): bool;
export fn matchesCompoundSelector(store: &GraphStore, elemIdx: usize, comp: &CompoundSelector): bool;
export fn matchesSelector(store: &GraphStore, elemIdx: usize, sel: &Selector): bool;
export fn matchesSelectorString(allocator: std.mem.Allocator, store: &GraphStore, elemIdx: usize, selectorStr: &[]u8): !bool;
export fn applyStyleSheetToElement(allocator: std.mem.Allocator, store: &mut GraphStore, sheet: &StyleSheet, elemIdx: usize): !void;
export fn updateAllStyles(allocator: std.mem.Allocator, store: &mut GraphStore, sheet: &StyleSheet): !void;
export enum StylePropType {
    Color,
    Number,
    Size,
    Opacity,
    Angle,
    Keyword,
    String,
    NumberList,
    Percent,
    Time
}

export enum StylePropGroup {
    Node,
    Edge,
    Core,
    Label,
    Visibility,
    Transition,
    Overlay
}

export class StylePropSpec {
    name: &[]u8,
    propType: StylePropType,
    group: StylePropGroup,
    defaultVal: &[]u8,
    minVal: f64,
    maxVal: f64,
}

export fn lookupStyleProperty(name: &[]u8): StylePropSpec?;
export fn isValidNodeShapeName(name: &[]u8): bool;
export fn isValidArrowShapeName(name: &[]u8): bool;
export fn isValidCurveStyleName(name: &[]u8): bool;
export enum LengthUnit {
    Px,
    Percent,
    Em,
    Rad,
    Deg,
    Unitless
}

export enum StyleValueKind {
    Keyword,
    Number,
    Color,
    String,
    DataMapper,
    MapDataNumber,
    MapDataColor
}

export class ParsedStyleValue {
    kind: StyleValueKind,
    raw: []u8,
    numVal: f64,
    unit: LengthUnit,
    colorVal: RgbaColor,
    mapperField: []u8,
    mapInMin: f64,
    mapInMax: f64,
    mapOutMin: f64,
    mapOutMax: f64,
    mapColorMin: RgbaColor,
    mapColorMax: RgbaColor,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !ParsedStyleValue;
    fn pfValue(): f64;
    fn evalNumber(data: PropertyMap, fallback: f64): f64;
    fn evalColor(allocator: std.mem.Allocator, data: PropertyMap, fallback: RgbaColor): RgbaColor;
    fn evalString(allocator: std.mem.Allocator, data: PropertyMap): ![]u8;
}

export fn parseStyleValue(allocator: std.mem.Allocator, rawIn: &[]u8): !ParsedStyleValue;
export class StyleDecl {
    name: []u8,
    value: ParsedStyleValue,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !StyleDecl;
}

export class RawCssBlock {
    selectorText: []u8,
    declarations: std.ArrayListUnmanaged(StyleDecl),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseCssStylesheet(allocator: std.mem.Allocator, css: &[]u8): !std.ArrayListUnmanaged(RawCssBlock);
export class StyleRule {
    selector: Selector,
    declarations: std.ArrayListUnmanaged(StyleDecl),
    order: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn specificity(): u32;
    fn setProp(_: auto, allocator: std.mem.Allocator, name: &[]u8, valStr: &[]u8): !void;
}

export class ComputedStyle {
    width: f64,
    height: f64,
    shape: &[]u8,
    backgroundColor: RgbaColor,
    backgroundOpacity: f64,
    borderWidth: f64,
    borderColor: RgbaColor,
    borderOpacity: f64,
    padding: f64,
    cornerRadius: f64,
    curveStyle: &[]u8,
    lineColor: RgbaColor,
    lineStyle: &[]u8,
    lineOpacity: f64,
    lineWidth: f64,
    arrowScale: f64,
    sourceArrowShape: &[]u8,
    targetArrowShape: &[]u8,
    midSourceArrowShape: &[]u8,
    midTargetArrowShape: &[]u8,
    sourceArrowColor: RgbaColor,
    targetArrowColor: RgbaColor,
    controlPointStepSize: f64,
    controlPointDistance: f64,
    controlPointWeight: f64,
    haystackRadius: f64,
    taxiDirection: &[]u8,
    taxiTurn: f64,
    loopDirection: f64,
    loopSweep: f64,
    label: []u8,
    color: RgbaColor,
    textOpacity: f64,
    fontSize: f64,
    fontFamily: &[]u8,
    textHalign: &[]u8,
    textValign: &[]u8,
    textMarginX: f64,
    textMarginY: f64,
    display: &[]u8,
    visibility: &[]u8,
    opacity: f64,
    zIndex: i32,
    events: bool,
    fn defaultNode(): ComputedStyle;
    fn defaultEdge(): ComputedStyle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isDisplayed(): bool;
    fn isVisible(): bool;
    fn applyDecl(_: auto, allocator: std.mem.Allocator, decl: StyleDecl, data: PropertyMap, isEdge: bool): !void;
}

export class StyleSheet {
    rules: std.ArrayListUnmanaged(StyleRule),
    fn init(): StyleSheet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn ruleCount(): usize;
    fn addRule(_: auto, allocator: std.mem.Allocator, selectorStr: &[]u8): !usize;
    fn addPropToRule(_: auto, allocator: std.mem.Allocator, ruleIdx: usize, name: &[]u8, valStr: &[]u8): !void;
    fn fromString(_: auto, allocator: std.mem.Allocator, css: &[]u8): !void;
    fn resetToDefault(_: auto, allocator: std.mem.Allocator): !void;
}

export class TransitionSpec {
    durationMs: f64,
    delayMs: f64,
    easing: EasingSpec,
}

export class StyleTransitionState {
    elemIdx: usize,
    fromStyle: ComputedStyle,
    toStyle: ComputedStyle,
    spec: TransitionSpec,
    elapsedMs: f64,
    completed: bool,
    fn init(elemIdx: usize, fromStyle: ComputedStyle, toStyle: ComputedStyle, spec: TransitionSpec): StyleTransitionState;
    fn step(_: auto, deltaMs: f64): ComputedStyle;
}

export fn interpolateComputedStyle(a: ComputedStyle, b: ComputedStyle, percent: f64, easing: EasingSpec): ComputedStyle;
export fn styleSheetToCss(allocator: std.mem.Allocator, sheet: &StyleSheet): ![]u8;
export fn computedStyleChanged(a: ComputedStyle, b: ComputedStyle): bool;
export class StyleValidationIssue {
    ruleIndex: usize,
    propertyName: []u8,
    message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StyleValidationReport {
    issues: std.ArrayListUnmanaged(StyleValidationIssue),
    fn init(): StyleValidationReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isValid(): bool;
}

export fn styleSheetToJson(allocator: std.mem.Allocator, sheet: &StyleSheet): ![]u8;
export fn styleSheetFromJson(allocator: std.mem.Allocator, sheet: &mut StyleSheet, jsonStr: &[]u8): !usize;
export fn validateStyleSheet(allocator: std.mem.Allocator, sheet: &StyleSheet): !StyleValidationReport;
export enum StyleTheme {
    Default,
    Dark,
    Blueprint,
    Publication
}

export fn applyThemePreset(allocator: std.mem.Allocator, sheet: &mut StyleSheet, theme: StyleTheme): !void;
export fn hashComputedStyle(st: &ComputedStyle): u32;
export class StyleRuleIndex {
    nodeRuleIndices: std.ArrayListUnmanaged(usize),
    edgeRuleIndices: std.ArrayListUnmanaged(usize),
    fn build(allocator: std.mem.Allocator, sheet: &StyleSheet): !StyleRuleIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ZoomLodConfig {
    minLabelZoom: f64,
    minArrowZoom: f64,
    minBorderZoom: f64,
    minEdgeZoom: f64,
    fn shouldDrawLabels(zoom: f64): bool;
    fn shouldDrawArrows(zoom: f64): bool;
    fn shouldDrawBorders(zoom: f64): bool;
    fn shouldDrawEdges(zoom: f64): bool;
}

export enum PaletteKind {
    Viridis,
    Plasma,
    Inferno,
    Blues,
    Reds,
    RdBu,
    OkabeIto,
    Set2
}

export fn getPaletteStops(kind: PaletteKind): &[]RgbColor;
export fn sampleColorRamp(kind: PaletteKind, tIn: f64): RgbaColor;
export fn categoryColor(kind: PaletteKind, categoryIdx: usize): RgbaColor;
export fn autoContrastTextColor(bg: RgbColor): RgbColor;
export enum ElementGroup {
    Nodes,
    Edges
}

export class ElementSpec {
    group: ElementGroup,
    id: &[]u8,
    source: &[]u8,
    target: &[]u8,
    parent: &[]u8,
    classes: &[]u8,
    position: Point,
    selected: bool,
    selectable: bool,
    locked: bool,
    grabbable: bool,
    pannable: bool,
}

export class Element {
    index: usize,
    group: ElementGroup,
    id: []u8,
    data: PropertyMap,
    scratch: PropertyMap,
    classes: StringSet,
    position: Point,
    width: f64,
    height: f64,
    selected: bool,
    selectable: bool,
    locked: bool,
    grabbable: bool,
    grabbed: bool,
    active: bool,
    pannable: bool,
    removed: bool,
    animated: bool,
    sourceIdx: usize,
    targetIdx: usize,
    parentIdx: usize,
    children: std.ArrayListUnmanaged(usize),
    incidentEdges: std.ArrayListUnmanaged(usize),
    bypassStyle: std.ArrayListUnmanaged(StyleDecl),
    style: ComputedStyle,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isNode(): bool;
    fn isEdge(): bool;
    fn isLoop(): bool;
    fn isSimple(): bool;
    fn isParent(): bool;
    fn isChildless(): bool;
    fn isChild(): bool;
    fn isOrphan(): bool;
    fn isInside(): bool;
    fn isVisible(): bool;
    fn isHidden(): bool;
    fn hasClass(name: &[]u8): bool;
    fn addClass(_: auto, allocator: std.mem.Allocator, classStr: &[]u8): !void;
    fn removeClass(_: auto, allocator: std.mem.Allocator, classStr: &[]u8): !void;
    fn toggleClass(_: auto, allocator: std.mem.Allocator, classStr: &[]u8): !void;
    fn setBypassStyle(_: auto, allocator: std.mem.Allocator, propName: &[]u8, valStr: &[]u8): !void;
    fn removeBypassStyle(_: auto, allocator: std.mem.Allocator, propName: &[]u8);
    fn nodeBoundingBox(): BoundingBox;
}

export class GraphStore {
    elements: std.ArrayListUnmanaged(Element),
    idIndex: StringIndexMap,
    idGen: IdGenerator,
    activeNodeCount: usize,
    activeEdgeCount: usize,
    batchDepth: usize,
    fn init(): GraphStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getIndexById(id: &[]u8): usize?;
    fn getElement(_: auto, idx: usize): (&Element)?;
    fn getElementMut(_: auto, idx: usize): (&mut Element)?;
    fn addNode(_: auto, allocator: std.mem.Allocator, idIn: &[]u8, pos: Point, parentId: &[]u8, classesStr: &[]u8): !usize;
    fn addEdge(_: auto, allocator: std.mem.Allocator, idIn: &[]u8, sourceId: &[]u8, targetId: &[]u8, classesStr: &[]u8): !usize;
    fn addElementSpec(_: auto, allocator: std.mem.Allocator, spec: ElementSpec): !usize;
    fn removeElement(_: auto, idx: usize): bool;
    fn restoreElement(_: auto, allocator: std.mem.Allocator, idx: usize): !bool;
    fn setParent(_: auto, allocator: std.mem.Allocator, nodeIdx: usize, newParentIdx: usize): !bool;
    fn nodeDegree(nodeIdx: usize, includeLoops: bool): usize;
    fn nodeIndegree(nodeIdx: usize, includeLoops: bool): usize;
    fn nodeOutdegree(nodeIdx: usize, includeLoops: bool): usize;
    fn elementBoundingBox(idx: usize): BoundingBox;
}

export class Collection {
    ids: std.ArrayListUnmanaged(usize),
    set: UsizeHashSet,
    fn empty(): Collection;
    fn fromSlice(allocator: std.mem.Allocator, indices: &[]usize): !Collection;
    fn single(allocator: std.mem.Allocator, idx: usize): !Collection;
    fn allActive(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn allNodes(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn allEdges(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Collection;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: usize): !bool;
    fn contains(idx: usize): bool;
    fn len(): usize;
    fn size(): usize;
    fn isEmpty(): bool;
    fn nonempty(): bool;
    fn first(): usize?;
    fn last(): usize?;
    fn get(i: usize): usize?;
    fn slice(allocator: std.mem.Allocator, start: usize, endIn: usize): !Collection;
    fn unionWith(allocator: std.mem.Allocator, other: &Collection): !Collection;
    fn difference(allocator: std.mem.Allocator, other: &Collection): !Collection;
    fn intersection(allocator: std.mem.Allocator, other: &Collection): !Collection;
    fn symmetricDifference(allocator: std.mem.Allocator, other: &Collection): !Collection;
    fn absoluteComplement(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn same(other: &Collection): bool;
    fn anySame(other: &Collection): bool;
    fn containsAll(other: &Collection): bool;
    fn nodes(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn edges(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn filterSelector(allocator: std.mem.Allocator, store: &GraphStore, sel: &Selector): !Collection;
    fn filter(allocator: std.mem.Allocator, store: &GraphStore, selectorStr: &[]u8): !Collection;
    fn not(allocator: std.mem.Allocator, store: &GraphStore, selectorStr: &[]u8): !Collection;
    fn filterFn(allocator: std.mem.Allocator, store: &GraphStore, pred: ElementPredicate): !Collection;
    fn isSelector(allocator: std.mem.Allocator, store: &GraphStore, selectorStr: &[]u8): !bool;
    fn allAre(allocator: std.mem.Allocator, store: &GraphStore, selectorStr: &[]u8): !bool;
    fn someFn(store: &GraphStore, pred: ElementPredicate): bool;
    fn everyFn(store: &GraphStore, pred: ElementPredicate): bool;
    fn sortBy(allocator: std.mem.Allocator, store: &GraphStore, cmp: ElementComparator): !Collection;
    fn zsort(allocator: std.mem.Allocator, store: &GraphStore): !Collection;
    fn select(store: &mut GraphStore);
    fn unselect(store: &mut GraphStore);
    fn lock(store: &mut GraphStore);
    fn unlock(store: &mut GraphStore);
    fn grabify(store: &mut GraphStore);
    fn ungrabify(store: &mut GraphStore);
    fn selectify(store: &mut GraphStore);
    fn unselectify(store: &mut GraphStore);
    fn addClass(allocator: std.mem.Allocator, store: &mut GraphStore, classStr: &[]u8): !void;
    fn removeClass(allocator: std.mem.Allocator, store: &mut GraphStore, classStr: &[]u8): !void;
    fn toggleClass(allocator: std.mem.Allocator, store: &mut GraphStore, classStr: &[]u8): !void;
    fn remove(store: &mut GraphStore): usize;
    fn restore(allocator: std.mem.Allocator, store: &mut GraphStore): !usize;
}

export fn compoundDepthOf(store: &GraphStore, idx: usize): usize;
export fn zOrderCompare(store: &GraphStore, aIdx: usize, bIdx: usize): i32;
export fn connectedEdges(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn connectedNodes(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn sources(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn targets(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn openNeighborhood(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn closedNeighborhood(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn neighborhood(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn edgesWith(allocator: std.mem.Allocator, store: &GraphStore, a: &Collection, b: &Collection): !Collection;
export fn edgesTo(allocator: std.mem.Allocator, store: &GraphStore, a: &Collection, b: &Collection): !Collection;
export fn incomers(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn outgoers(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn predecessors(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn successors(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn roots(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn leaves(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn components(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !std.ArrayListUnmanaged(Collection);
export fn parallelEdges(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn codirectedEdges(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export class DegreeStats {
    totalDegree: usize,
    minDegree: usize,
    maxDegree: usize,
    minIndegree: usize,
    maxIndegree: usize,
    minOutdegree: usize,
    maxOutdegree: usize,
}

export fn computeDegreeStats(store: &GraphStore, col: &Collection, includeLoops: bool): DegreeStats;
export fn parent(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn parents(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn ancestors(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn children(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn descendants(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn siblings(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn commonAncestors(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn orphans(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn nonorphans(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): !Collection;
export fn lowestCommonAncestor(allocator: std.mem.Allocator, store: &GraphStore, aIdx: usize, bIdx: usize): !usize?;
export class BoundingBoxOptions {
    includeNodes: bool,
    includeEdges: bool,
    includeLabels: bool,
    includeMainLabels: bool,
    includeOverlays: bool,
}

export fn collectionBoundingBox(store: &GraphStore, col: &Collection, opts: BoundingBoxOptions): BoundingBox;
export fn collectionRenderedBoundingBox(store: &GraphStore, col: &Collection, zoom: f64, pan: Point, opts: BoundingBoxOptions): BoundingBox;
export fn shiftCollection(store: &mut GraphStore, col: &Collection, dx: f64, dy: f64);
export fn setNodePosition(store: &mut GraphStore, nodeIdx: usize, newPos: Point);
export fn nodeRenderedPosition(store: &GraphStore, nodeIdx: usize, zoom: f64, pan: Point): Point;
export fn setNodeRenderedPosition(store: &mut GraphStore, nodeIdx: usize, rendered: Point, zoom: f64, pan: Point);
export fn nodeOuterWidth(store: &GraphStore, nodeIdx: usize): f64;
export fn nodeOuterHeight(store: &GraphStore, nodeIdx: usize): f64;
export fn edgeMidpoint(store: &GraphStore, edgeIdx: usize): Point;
export class LayoutDim {
    w: f64,
    h: f64,
}

export fn nodeLayoutDimensions(store: &GraphStore, nodeIdx: usize, includeLabels: bool): LayoutDim;
export fn collectionGetData(store: &GraphStore, col: &Collection, key: &[]u8): Value?;
export fn collectionSetData(allocator: std.mem.Allocator, store: &mut GraphStore, col: &Collection, key: &[]u8, val: Value): !void;
export fn collectionRemoveData(allocator: std.mem.Allocator, store: &mut GraphStore, col: &Collection, key: &[]u8);
export fn writeElementJson(allocator: std.mem.Allocator, store: &GraphStore, idx: usize, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn collectionToJson(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection): ![]u8;
export class SearchOptions {
    directed: bool,
    visit: SearchVisitor?,
    targetIdx: usize?,
}

export class SearchResult {
    path: Collection,
    found: usize?,
    visitedOrder: std.ArrayListUnmanaged(usize),
    depths: std.ArrayListUnmanaged(usize),
    parentNode: std.ArrayListUnmanaged(usize),
    parentEdge: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reconstructPath(allocator: std.mem.Allocator, goalIdx: usize): !Collection;
}

export fn breadthFirstSearch(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootsCol: &Collection, opts: SearchOptions): !SearchResult;
export fn depthFirstSearch(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootsCol: &Collection, opts: SearchOptions): !SearchResult;
export class TopologicalSortResult {
    order: std.ArrayListUnmanaged(usize),
    hasCycle: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn topologicalSort(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !TopologicalSortResult;
export class BipartiteResult {
    isBipartite: bool,
    left: Collection,
    right: Collection,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn checkBipartite(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !BipartiteResult;
export fn hasCycle(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !bool;
export fn defaultEdgeWeight(store: &GraphStore, edgeIdx: usize): f64;
export fn euclideanHeuristic(store: &GraphStore, nodeIdx: usize, goalIdx: usize): f64;
export fn manhattanHeuristic(store: &GraphStore, nodeIdx: usize, goalIdx: usize): f64;
export class DijkstraOptions {
    directed: bool,
    weightFn: EdgeWeightFn,
}

export class DijkstraResult {
    rootIdx: usize,
    distances: []f64,
    prevNode: []usize,
    prevEdge: []usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn distanceTo(nodeIdx: usize): f64;
    fn pathTo(allocator: std.mem.Allocator, targetIdx: usize): !Collection;
}

export fn dijkstra(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, opts: DijkstraOptions): !DijkstraResult;
export class AStarOptions {
    directed: bool,
    weightFn: EdgeWeightFn,
    heuristicFn: HeuristicFn,
}

export class AStarResult {
    found: bool,
    distance: f64,
    path: Collection,
    steps: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn aStar(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, goalIdx: usize, opts: AStarOptions): !AStarResult;
export class BellmanFordOptions {
    directed: bool,
    weightFn: EdgeWeightFn,
}

export class BellmanFordResult {
    rootIdx: usize,
    hasNegativeWeightCycle: bool,
    distances: []f64,
    prevNode: []usize,
    prevEdge: []usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn distanceTo(nodeIdx: usize): f64;
    fn pathTo(allocator: std.mem.Allocator, targetIdx: usize): !Collection;
}

export fn bellmanFord(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, opts: BellmanFordOptions): !BellmanFordResult;
export class FloydWarshallOptions {
    directed: bool,
    weightFn: EdgeWeightFn,
}

export class FloydWarshallResult {
    nodeIndices: []usize,
    elemToDense: []usize,
    distMatrix: []f64,
    nextNode: []usize,
    nextEdge: []usize,
    numNodes: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn distance(fromElemIdx: usize, toElemIdx: usize): f64;
    fn path(allocator: std.mem.Allocator, fromElemIdx: usize, toElemIdx: usize): !Collection;
    fn diameter(): f64;
}

export fn floydWarshall(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: FloydWarshallOptions): !FloydWarshallResult;
export class MstResult {
    tree: Collection,
    totalWeight: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MstOptions {
    weightFn: &(&GraphStore, usize) => f64,
}

export fn kruskal(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: MstOptions): !MstResult;
export fn prim(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: MstOptions): !MstResult;
export class SccResult {
    components: std.ArrayListUnmanaged(Collection),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn tarjanStronglyConnected(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !SccResult;
export fn kosarajuStronglyConnected(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !SccResult;
export class BiconnectedResult {
    cut: Collection,
    components: std.ArrayListUnmanaged(Collection),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn hopcroftTarjanBiconnected(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !BiconnectedResult;
export class MinCutResult {
    cut: Collection,
    partition1: Collection,
    partition2: Collection,
    cutSize: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn kargerStein(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, seed: u64): !MinCutResult;
export class HierholzerResult {
    found: bool,
    trail: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn hierholzer(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, directed: bool): !HierholzerResult;
export class MatchingPair {
    leftIdx: usize,
    rightIdx: usize,
}

export class MatchingResult {
    pairs: std.ArrayListUnmanaged(MatchingPair),
    size: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn hopcroftKarp(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, leftNodes: &Collection): !MatchingResult;
export class DegreeCentralityOptions {
    directed: bool,
    alpha: f64,
    weightFn: &(&GraphStore, usize) => f64,
}

export class DegreeCentralityScore {
    degree: f64,
    indegree: f64,
    outdegree: f64,
}

export class DegreeCentralityNormalizedResult {
    scores: []DegreeCentralityScore,
    maxDegree: f64,
    maxIndegree: f64,
    maxOutdegree: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn degreeOf(nodeIdx: usize): f64;
    fn indegreeOf(nodeIdx: usize): f64;
    fn outdegreeOf(nodeIdx: usize): f64;
}

export fn degreeCentrality(store: &GraphStore, scope: &Collection, nodeIdx: usize, opts: DegreeCentralityOptions): DegreeCentralityScore;
export fn degreeCentralityNormalized(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: DegreeCentralityOptions): !DegreeCentralityNormalizedResult;
export class ClosenessOptions {
    directed: bool,
    harmonic: bool,
    weightFn: &(&GraphStore, usize) => f64,
}

export fn closenessCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, opts: ClosenessOptions): !f64;
export class ClosenessNormalizedResult {
    raw: []f64,
    maxVal: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn closeness(nodeIdx: usize): f64;
    fn closenessNormalized(nodeIdx: usize): f64;
}

export fn closenessCentralityNormalized(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: ClosenessOptions): !ClosenessNormalizedResult;
export class BetweennessOptions {
    directed: bool,
}

export class BetweennessResult {
    scores: []f64,
    maxScore: f64,
    minScore: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn betweenness(nodeIdx: usize): f64;
    fn betweennessNormalized(nodeIdx: usize): f64;
}

export fn betweennessCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: BetweennessOptions): !BetweennessResult;
export class PageRankOptions {
    dampingFactor: f64,
    precision: f64,
    iterations: usize,
    directed: bool,
}

export class PageRankResult {
    ranks: []f64,
    iterationsRun: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn rank(nodeIdx: usize): f64;
}

export fn pageRank(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: PageRankOptions): !PageRankResult;
export class HitsResult {
    hubs: []f64,
    authorities: []f64,
    iterationsRun: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hub(nodeIdx: usize): f64;
    fn authority(nodeIdx: usize): f64;
}

export fn hits(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxIter: usize, tol: f64): !HitsResult;
export enum DistanceMetric {
    Euclidean,
    SquaredEuclidean,
    Manhattan,
    Max,
    Cosine,
    Jaccard,
    Hamming,
    Canberra
}

export fn euclideanDistance(a: &[]f64, b: &[]f64): f64;
export fn squaredEuclideanDistance(a: &[]f64, b: &[]f64): f64;
export fn manhattanDistance(a: &[]f64, b: &[]f64): f64;
export fn chebyshevDistance(a: &[]f64, b: &[]f64): f64;
export fn cosineDistance(a: &[]f64, b: &[]f64): f64;
export fn jaccardDistance(a: &[]f64, b: &[]f64): f64;
export fn hammingDistance(a: &[]f64, b: &[]f64): f64;
export fn canberraDistance(a: &[]f64, b: &[]f64): f64;
export fn computeDistance(metric: DistanceMetric, a: &[]f64, b: &[]f64): f64;
export fn pairwiseDistanceMatrix(allocator: std.mem.Allocator, vectors: &[]&[]f64, metric: DistanceMetric): ![]f64;
export class ClusterResult {
    clusters: std.ArrayListUnmanaged(Collection),
    iterations: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MarkovClusteringOptions {
    expandFactor: usize,
    inflateFactor: f64,
    multFactor: f64,
    maxIterations: usize,
    weightFn: &(&GraphStore, usize) => f64,
}

export fn markovClustering(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: MarkovClusteringOptions): !ClusterResult;
export class KMeansOptions {
    k: usize,
    maxIterations: usize,
    metric: DistanceMetric,
    seed: u64,
}

export fn kMeans(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: KMeansOptions): !ClusterResult;
export fn kMedoids(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: KMeansOptions): !ClusterResult;
export class FuzzyCMeansOptions {
    k: usize,
    m: f64,
    sensitivityThreshold: f64,
    maxIterations: usize,
    metric: DistanceMetric,
    seed: u64,
}

export fn fuzzyCMeans(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: FuzzyCMeansOptions): !ClusterResult;
export enum LinkageMode {
    Single,
    Complete,
    Mean
}

export class HierarchicalOptions {
    metric: DistanceMetric,
    linkage: LinkageMode,
    threshold: f64,
    maxClusters: usize,
}

export fn hierarchicalClustering(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: HierarchicalOptions): !ClusterResult;
export class AffinityPropagationOptions {
    damping: f64,
    maxIterations: usize,
    convergenceIter: usize,
    metric: DistanceMetric,
}

export fn affinityPropagation(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: AffinityPropagationOptions): !ClusterResult;
export class MaxFlowResult {
    maxFlow: f64,
    augmentingPaths: usize,
    sourceSideCut: Collection,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn edmondsKarpMaxFlow(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, sourceIdx: usize, sinkIdx: usize, directed: bool): !MaxFlowResult;
export class ClusteringCoeffResult {
    localCoeff: []f64,
    totalTriangles: usize,
    averageClustering: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ofNode(nodeIdx: usize): f64;
}

export fn clusteringCoefficients(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !ClusteringCoeffResult;
export class CorenessResult {
    coreNumbers: []usize,
    degeneracy: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn coreOf(nodeIdx: usize): usize;
}

export fn kCoreDecomposition(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !CorenessResult;
export class CommunityResult {
    labels: []usize,
    modularity: f64,
    iterations: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn communityOf(nodeIdx: usize): usize;
}

export fn labelPropagationCommunities(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxIter: usize): !CommunityResult;
export class GraphMetricsResult {
    diameter: f64,
    radius: f64,
    center: Collection,
    periphery: Collection,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeGraphMetrics(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !GraphMetricsResult;
export class DenseGraphMatrix {
    nodeIds: []usize,
    elemToDense: []usize,
    data: []f64,
    n: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(r: usize, c: usize): f64;
    fn set(_: auto, r: usize, c: usize, val: f64);
    fn matVec(x: &[]f64, out: []f64);
}

export fn buildAdjacencyMatrix(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !DenseGraphMatrix;
export fn buildLaplacianMatrix(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, normalized: bool): !DenseGraphMatrix;
export class VectorCentralityResult {
    scores: []f64,
    eigenvalue: f64,
    iterations: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn scoreOf(nodeIdx: usize): f64;
}

export fn eigenvectorCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxIter: usize, tol: f64): !VectorCentralityResult;
export fn katzCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, alpha: f64, beta: f64, maxIter: usize, tol: f64): !VectorCentralityResult;
export class SpectralBisectionResult {
    partitionA: Collection,
    partitionB: Collection,
    fiedlerValues: []f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn spectralBisection(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxIter: usize): !SpectralBisectionResult;
export class CliquesResult {
    cliques: std.ArrayListUnmanaged(Collection),
    maxCliqueSize: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn bronKerboschCliques(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxCliques: usize): !CliquesResult;
export class ColoringResult {
    colors: []usize,
    numColors: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn colorOf(nodeIdx: usize): usize;
}

export fn greedyGraphColoring(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !ColoringResult;
export fn findBridges(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !Collection;
export class SimplePathsResult {
    paths: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn allSimplePaths(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, srcIdx: usize, tgtIdx: usize, directed: bool, maxDepth: usize, maxPaths: usize): !SimplePathsResult;
export fn weisfeilerLehmanHash(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, iterations: usize): !u32;
export fn graphDensity(store: &GraphStore, scope: &Collection, directed: bool): f64;
export fn isTree(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !bool;
export class TreeDiameterResult {
    endpointA: usize,
    endpointB: usize,
    length: usize,
    centerNode: usize,
    path: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn treeDiameter(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !TreeDiameterResult;
export class DagCriticalPathResult {
    isDag: bool,
    totalWeight: f64,
    path: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn dagLongestPath(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !DagCriticalPathResult;
export fn dagRedundantEdges(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !Collection;
export class DominatorTreeResult {
    idom: []usize,
    entryIdx: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn immediateDominator(nodeIdx: usize): usize;
}

export fn computeDominators(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, entryIdx: usize): !DominatorTreeResult;
export class RandomWalkOptions {
    walkLength: usize,
    numWalks: usize,
    directed: bool,
    seed: u64,
    returnParamP: f64,
    inOutParamQ: f64,
}

export class WalkCorpus {
    walks: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    fn init(): WalkCorpus;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalSteps(): usize;
}

export fn generateSingleWalk(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, startIdx: usize, opts: RandomWalkOptions, rng: &mut Rng): !std.ArrayListUnmanaged(usize);
export fn generateWalkCorpus(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: RandomWalkOptions): !WalkCorpus;
export class RwrOptions {
    restartProb: f64,
    maxIterations: usize,
    tolerance: f64,
    directed: bool,
}

export class RwrResult {
    scores: []f64,
    iterations: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn scoreOf(nodeIdx: usize): f64;
}

export fn randomWalkWithRestart(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, seedNodes: &Collection, opts: RwrOptions): !RwrResult;
export fn heatKernelDiffusion(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, initialHeat: &[]f64, timeT: f64, steps: usize): ![]f64;
export class SimRankResult {
    nodeIds: []usize,
    elemToDense: []usize,
    matrix: []f64,
    numNodes: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn similarity(uIdx: usize, vIdx: usize): f64;
}

export fn simRank(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, decayC: f64, iterations: usize): !SimRankResult;
export enum LinkPredictionMetric {
    CommonNeighbors,
    Jaccard,
    AdamicAdar,
    ResourceAllocation,
    PreferentialAttachment,
    SaltonCosine,
    Sorensen,
    HubPromoted,
    HubDepressed
}

export class LinkCandidate {
    uIdx: usize,
    vIdx: usize,
    score: f64,
}

export fn linkPredictionScore(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, uIdx: usize, vIdx: usize, metric: LinkPredictionMetric): !f64;
export fn predictTopLinks(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, metric: LinkPredictionMetric, topK: usize): !std.ArrayListUnmanaged(LinkCandidate);
export fn directedReciprocity(store: &GraphStore, scope: &Collection): f64;
export fn degreeAssortativity(store: &GraphStore, scope: &Collection): f64;
export fn richClubCoefficient(store: &GraphStore, scope: &Collection, minDegreeExclusive: usize): f64;
export class TriadCensus {
    c003: usize,
    c012: usize,
    c102: usize,
    c021D: usize,
    c021U: usize,
    c021C: usize,
    c111D: usize,
    c111U: usize,
    c030T: usize,
    c030C: usize,
    c201: usize,
    c120D: usize,
    c120U: usize,
    c120C: usize,
    c210: usize,
    c300: usize,
    fn totalTriads(): usize;
}

export fn directedTriadCensus(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !TriadCensus;
export fn vertexCoverApprox(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !Collection;
export fn maximalIndependentSet(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !Collection;
export fn reverseCuthillMcKee(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !std.ArrayListUnmanaged(usize);
export class SteinerTreeResult {
    subgraph: Collection,
    totalWeight: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn steinerTreeApprox(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, terminals: &Collection): !SteinerTreeResult;
export class TspResult {
    tour: std.ArrayListUnmanaged(usize),
    totalDistance: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn tspTwoOpt(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxPasses: usize): !TspResult;
export class FlowEdge {
    to: usize,
    rev: usize,
    cap: f64,
    cost: f64,
    flow: f64,
}

export class FlowNetwork {
    adj: []std.ArrayListUnmanaged(FlowEdge),
    numNodes: usize,
    fn init(allocator: std.mem.Allocator, n: usize): !FlowNetwork;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addDirectedEdge(_: auto, allocator: std.mem.Allocator, u: usize, v: usize, cap: f64, cost: f64): !void;
    fn dinicMaxFlow(_: auto, allocator: std.mem.Allocator, source: usize, sink: usize): !f64;
    fn dinicDfs(_: auto, u: usize, sink: usize, pushed: f64, level: &[]i32, ptr: []usize): f64;
    fn minCostMaxFlow(_: auto, allocator: std.mem.Allocator, source: usize, sink: usize, maxFlowLimit: f64): !MinCostFlowResult;
}

export class MinCostFlowResult {
    flow: f64,
    totalCost: f64,
    augmentations: usize,
}

export fn buildFlowNetworkFromStore(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !struct { net: FlowNetwork, elemToDense: []usize, nodeIds: []usize };
export fn dinicMaxFlowOnStore(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, sourceElemIdx: usize, sinkElemIdx: usize, directed: bool): !f64;
export fn minCostMaxFlowOnStore(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, sourceElemIdx: usize, sinkElemIdx: usize, directed: bool): !MinCostFlowResult;
export class PlanarityCheckResult {
    satisfiesEulerBound: bool,
    satisfiesTriangleFreeBound: bool,
    hasK5Subgraph: bool,
    isLikelyPlanar: bool,
    nodeCount: usize,
    simpleEdgeCount: usize,
}

export fn checkPlanarityBounds(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !PlanarityCheckResult;
export class LayoutQualityReport {
    edgeCrossings: usize,
    nodeOverlaps: usize,
    nodeEdgeOverlaps: usize,
    meanEdgeLength: f64,
    edgeLengthStdDev: f64,
    minNodeSeparation: f64,
    boundingBoxAspectRatio: f64,
    minCrossingAngleRad: f64,
}

export fn evaluateLayoutQuality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !LayoutQualityReport;
export class TemporalEdge {
    source: usize,
    target: usize,
    startTime: f64,
    duration: f64,
    edgeIdx: usize,
}

export class TemporalGraph {
    events: std.ArrayListUnmanaged(TemporalEdge),
    fn init(): TemporalGraph;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addEvent(_: auto, allocator: std.mem.Allocator, ev: TemporalEdge): !void;
    fn sortChronologically(_: auto);
    fn fromGraphStore(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !TemporalGraph;
    fn snapshotWindow(allocator: std.mem.Allocator, tStart: f64, tEnd: f64): !Collection;
    fn earliestArrival(allocator: std.mem.Allocator, numElements: usize, sourceIdx: usize, startTime: f64, endTime: f64): ![]f64;
    fn burstiness(): f64;
}

export class HyperEdge {
    id: []u8,
    members: std.ArrayListUnmanaged([]u8),
    weight: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn cardinality(): usize;
}

export class HyperGraph {
    edges: std.ArrayListUnmanaged(HyperEdge),
    fn init(): HyperGraph;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addHyperEdge(_: auto, allocator: std.mem.Allocator, id: &[]u8, memberIds: &[]&[]u8, weight: f64): !void;
    fn toCliqueExpansion(allocator: std.mem.Allocator, store: &mut GraphStore): !usize;
    fn toStarExpansion(allocator: std.mem.Allocator, store: &mut GraphStore): !usize;
    fn nodeHyperDegree(nodeId: &[]u8): usize;
}

export class CsrGraphMatrix {
    numNodes: usize,
    nodeIds: []usize,
    elemToDense: []usize,
    rowPtr: []usize,
    colIdx: []usize,
    values: []f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn nnz(): usize;
    fn spmv(x: &[]f64, out: []f64);
    fn rowSum(r: usize): f64;
}

export fn buildCsrMatrix(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !CsrGraphMatrix;
export class BiDijkstraResult {
    found: bool,
    distance: f64,
    meetingNode: usize,
    pathNodes: std.ArrayListUnmanaged(usize),
    nodesExpanded: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn bidirectionalDijkstra(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, srcIdx: usize, tgtIdx: usize, directed: bool): !BiDijkstraResult;
export class WeightedPath {
    nodes: std.ArrayListUnmanaged(usize),
    cost: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eqlNodes(other: &WeightedPath): bool;
}

export class KShortestPathsResult {
    paths: std.ArrayListUnmanaged(WeightedPath),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn yenKShortestPaths(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, srcIdx: usize, tgtIdx: usize, k: usize, directed: bool): !KShortestPathsResult;
export fn graphGirth(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !usize;
export class LouvainResult {
    communities: []usize,
    modularity: f64,
    numCommunities: usize,
    passes: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn communityOf(nodeIdx: usize): usize;
}

export fn louvainCommunities(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxPasses: usize): !LouvainResult;
export fn clusterConductance(store: &GraphStore, scope: &Collection, cluster: &Collection): f64;
export fn randIndex(nodeIds: &[]usize, labelsA: &[]usize, labelsB: &[]usize): f64;
export class SubgraphMatch {
    mapping: []usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SubgraphSearchResult {
    matches: std.ArrayListUnmanaged(SubgraphMatch),
    fn init(): SubgraphSearchResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn findSubgraphIsomorphisms(allocator: std.mem.Allocator, pattern: &GraphStore, target: &GraphStore, directed: bool, maxMatches: usize): !SubgraphSearchResult;
export fn graphNodeJaccardSimilarity(a: &GraphStore, b: &GraphStore): f64;
export class SpectralEmbedding {
    nodeIds: []usize,
    xCoords: []f64,
    yCoords: []f64,
    lambda2: f64,
    lambda3: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeSpectralEmbedding2D(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, maxIter: usize): !SpectralEmbedding;
export fn runSpectralLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, bounds: LayoutBounds, padding: f64): !LayoutRunStats;
export fn graphDirichletEnergy(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, signal: &[]f64): !f64;
export fn graphLowPassFilter(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, signal: &[]f64, alpha: f64, steps: usize): ![]f64;
export class AssignmentResult {
    rowToCol: []usize,
    totalCost: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn hungarianMinCost(allocator: std.mem.Allocator, costMatrix: &[]f64, n: usize): !AssignmentResult;
export fn hungarianMaxWeight(allocator: std.mem.Allocator, weightMatrix: &[]f64, n: usize): !AssignmentResult;
export class GomoryHuEdge {
    uElemIdx: usize,
    vElemIdx: usize,
    cutWeight: f64,
}

export class GomoryHuTree {
    edges: std.ArrayListUnmanaged(GomoryHuEdge),
    fn init(): GomoryHuTree;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn globalMinCutWeight(): f64;
}

export fn buildGomoryHuTree(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !GomoryHuTree;
export class JohnsonResult {
    hasNegativeCycle: bool,
    nodeIds: []usize,
    elemToDense: []usize,
    distMatrix: []f64,
    numNodes: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn distance(fromElemIdx: usize, toElemIdx: usize): f64;
}

export fn johnsonAllPairs(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !JohnsonResult;
export class WidestPathResult {
    found: bool,
    bottleneckCapacity: f64,
    pathNodes: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn widestPath(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, srcIdx: usize, tgtIdx: usize, directed: bool): !WidestPathResult;
export class ReachabilityMatrix {
    nodeIds: []usize,
    elemToDense: []usize,
    bits: []bool,
    n: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn canReach(fromElemIdx: usize, toElemIdx: usize): bool;
}

export fn computeReachabilityMatrix(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !ReachabilityMatrix;
export class RankedNode {
    elemIdx: usize,
    score: f64,
}

export fn rankTopKNodes(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, scores: &[]f64, k: usize): !std.ArrayListUnmanaged(RankedNode);
export fn decayCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, delta: f64, directed: bool): ![]f64;
export fn edgeBetweennessCentrality(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): ![]f64;
export fn disjointUnion(allocator: std.mem.Allocator, g: &GraphStore, h: &GraphStore, out: &mut GraphStore): !usize;
export fn graphJoin(allocator: std.mem.Allocator, g: &GraphStore, h: &GraphStore, out: &mut GraphStore): !usize;
export fn cartesianProduct(allocator: std.mem.Allocator, g: &GraphStore, h: &GraphStore, out: &mut GraphStore): !usize;
export fn tensorProduct(allocator: std.mem.Allocator, g: &GraphStore, h: &GraphStore, out: &mut GraphStore): !usize;
export fn maximumSpanningTree(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !MstResult;
export fn shortestPathTree(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, rootIdx: usize, directed: bool): !Collection;
export class CycleBasisResult {
    cycles: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    fn init(): CycleBasisResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn cyclomaticNumber(): usize;
}

export fn fundamentalCycleBasis(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !CycleBasisResult;
export class WeightedMatchingResult {
    matchedEdges: Collection,
    totalWeight: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn greedyMaxWeightMatching(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !WeightedMatchingResult;
export class EdgeColoringResult {
    edgeColors: []usize,
    chromaticIndex: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn colorOf(edgeIdx: usize): usize;
}

export fn greedyEdgeColoring(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !EdgeColoringResult;
export fn konigBipartiteVertexCover(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, leftNodes: &Collection): !Collection;
export fn dsaturGraphColoring(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !ColoringResult;
export fn isProperColoring(store: &GraphStore, scope: &Collection, colors: &[]usize): bool;
export fn colorClasses(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, res: &ColoringResult): !std.ArrayListUnmanaged(Collection);
export fn buildSccCondensationDag(allocator: std.mem.Allocator, src: &GraphStore, scope: &Collection, dst: &mut GraphStore): !usize;
export fn twoEdgeConnectedComponents(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !std.ArrayListUnmanaged(Collection);
export enum EulerianKind {
    None,
    Trail,
    Circuit
}

export fn checkEulerian(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !EulerianKind;
export fn regularDegree(store: &GraphStore, scope: &Collection): usize?;
export fn satisfiesDiracHamiltonian(store: &GraphStore, scope: &Collection): bool;
export fn extractKCoreSubgraph(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, k: usize): !Collection;
export fn nodeEccentricities(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): ![]f64;
export fn pathTotalWeight(store: &GraphStore, scope: &Collection, nodePath: &[]usize, directed: bool): f64;
export fn countShortestPaths(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, srcIdx: usize, tgtIdx: usize, directed: bool): !u64;
export enum LayoutKind {
    Null,
    Preset,
    Random,
    Grid,
    Circle,
    Concentric,
    Breadthfirst,
    Cose
}

export class LayoutBounds {
    x1: f64,
    y1: f64,
    w: f64,
    h: f64,
    fn fromBoundingBox(bb: BoundingBox): LayoutBounds;
    fn x2(): f64;
    fn y2(): f64;
    fn center(): Point;
}

export class LayoutRunStats {
    nodesPositioned: usize,
    iterations: usize,
    converged: bool,
    boundingBox: BoundingBox,
}

export fn collectLayoutNodes(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, leafOnly: bool): !std.ArrayListUnmanaged(usize);
export fn applyPositions(store: &mut GraphStore, nodeIds: &[]usize, positions: &[]Point): LayoutRunStats;
export fn fitPositionsToBounds(positions: []Point, bounds: LayoutBounds, padding: f64);
export fn updateCompoundParentCenters(store: &mut GraphStore, scope: &Collection);
export class NullLayoutOptions {
    origin: Point,
}

export fn runNullLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: NullLayoutOptions): !LayoutRunStats;
export class PresetPositionEntry {
    id: &[]u8,
    position: Point,
}

export class PresetLayoutOptions {
    positions: &[]PresetPositionEntry,
    fit: bool,
    padding: f64,
    bounds: LayoutBounds,
}

export fn runPresetLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: PresetLayoutOptions): !LayoutRunStats;
export class RandomLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    seed: u64,
}

export fn runRandomLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: RandomLayoutOptions): !LayoutRunStats;
export class GridLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    rows: usize?,
    cols: usize?,
    condense: bool,
    avoidOverlap: bool,
    avoidOverlapPadding: f64,
    spacingFactor: f64,
    includeLabels: bool,
}

export fn runGridLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: GridLayoutOptions): !LayoutRunStats;
export class CircleLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    radius: f64?,
    startAngle: f64,
    sweep: f64?,
    clockwise: bool,
    avoidOverlap: bool,
    spacingFactor: f64,
    includeLabels: bool,
}

export fn runCircleLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: CircleLayoutOptions): !LayoutRunStats;
export fn defaultConcentricMetric(store: &GraphStore, nodeIdx: usize): f64;
export class ConcentricLayoutOptions {
    bounds: LayoutBounds,
    startAngle: f64,
    sweep: f64?,
    clockwise: bool,
    equidistant: bool,
    minNodeSpacing: f64,
    avoidOverlap: bool,
    spacingFactor: f64,
    levelWidth: f64?,
    metricFn: ConcentricMetricFn,
}

export fn runConcentricLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: ConcentricLayoutOptions): !LayoutRunStats;
export class BreadthfirstLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    directed: bool,
    circle: bool,
    grid: bool,
    spacingFactor: f64,
    maximal: bool,
    avoidOverlap: bool,
    rootIds: &[]&[]u8,
}

export fn runBreadthfirstLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: BreadthfirstLayoutOptions): !LayoutRunStats;
export class CoseLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    randomize: bool,
    seed: u64,
    componentSpacing: f64,
    nodeRepulsion: f64,
    nodeOverlap: f64,
    idealEdgeLength: f64,
    edgeElasticity: f64,
    nestingFactor: f64,
    gravity: f64,
    numIter: usize,
    initialTemp: f64,
    coolingFactor: f64,
    minTemp: f64,
    maxNodeDisplacement: f64,
}

export fn runCoseLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: CoseLayoutOptions): !LayoutRunStats;
export class BarnesHutQuadTree {
    nodes: std.ArrayListUnmanaged(QuadNode),
    rootIdx: usize,
    theta: f64,
    fn init(theta: f64): BarnesHutQuadTree;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn build(_: auto, allocator: std.mem.Allocator, positions: &[]Point): !void;
    fn quadrantOf(node: QuadNode, p: Point): usize;
    fn ensureChild(_: auto, allocator: std.mem.Allocator, nodeIdx: usize, quad: usize): !usize;
    fn insertBody(_: auto, allocator: std.mem.Allocator, nodeIdx: usize, bodyIdx: usize, p: Point, allPos: &[]Point, depth: usize): !void;
    fn computeRepulsion(bodyIdx: usize, p: Point, kRep: f64): Point;
    fn evalNode(nodeIdx: usize, bodyIdx: usize, p: Point, kRep: f64): Point;
}

export class FruchtermanReingoldOptions {
    bounds: LayoutBounds,
    iterations: usize,
    gravity: f64,
    seed: u64,
    useBarnesHut: bool,
}

export fn runFruchtermanReingoldLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: FruchtermanReingoldOptions): !LayoutRunStats;
export fn packDisconnectedComponents(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, spacing: f64, maxRowWidth: f64): !usize;
export enum RankDirection {
    TopBottom,
    BottomTop,
    LeftRight,
    RightLeft
}

export class SugiyamaLayoutOptions {
    bounds: LayoutBounds,
    rankDir: RankDirection,
    nodeSep: f64,
    rankSep: f64,
    crossingSweeps: usize,
    padding: f64,
}

export fn runSugiyamaLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: SugiyamaLayoutOptions): !LayoutRunStats;
export class RadialTreeOptions {
    bounds: LayoutBounds,
    ringSpacing: f64,
    rootId: &[]u8,
}

export fn runRadialTreeLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: RadialTreeOptions): !LayoutRunStats;
export class StressMajorizationOptions {
    bounds: LayoutBounds,
    idealEdgeLength: f64,
    iterations: usize,
    epsilon: f64,
    seed: u64,
}

export fn runStressMajorizationLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: StressMajorizationOptions): !LayoutRunStats;
export class ForceAtlas2Options {
    bounds: LayoutBounds,
    iterations: usize,
    linLogMode: bool,
    outboundAttractionDistribution: bool,
    adjustSizes: bool,
    edgeWeightInfluence: f64,
    scalingRatio: f64,
    strongGravityMode: bool,
    gravity: f64,
    jitterTolerance: f64,
    seed: u64,
}

export fn runForceAtlas2Layout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: ForceAtlas2Options): !LayoutRunStats;
export enum TreeOrientation {
    TopDown,
    BottomUp,
    LeftRight,
    RightLeft
}

export class TidyTreeOptions {
    bounds: LayoutBounds,
    orientation: TreeOrientation,
    siblingSpacing: f64,
    subtreeSpacing: f64,
    levelHeight: f64,
    rootId: &[]u8,
}

export fn runTidyTreeLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: TidyTreeOptions): !LayoutRunStats;
export class BundledEdgePath {
    edgeIdx: usize,
    points: std.ArrayListUnmanaged(Point),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EdgeBundlingOptions {
    subdivisions: usize,
    iterations: usize,
    springConstant: f64,
    stepSize: f64,
    compatibilityThreshold: f64,
}

export fn edgeCompatibilityScore(p0: Point, p1: Point, q0: Point, q1: Point): f64;
export fn bundleEdges(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, opts: EdgeBundlingOptions): !std.ArrayListUnmanaged(BundledEdgePath);
export fn smoothPolylineChaikin(allocator: std.mem.Allocator, input: &[]Point, iterations: usize): ![]Point;
export fn catmullRomPoint(p0: Point, p1: Point, p2: Point, p3: Point, t: f64): Point;
export enum ConstraintAxis {
    X,
    Y
}

export class SeparationConstraint {
    axis: ConstraintAxis,
    leftIdx: usize,
    rightIdx: usize,
    gap: f64,
    equality: bool,
}

export class AlignmentConstraint {
    axis: ConstraintAxis,
    nodeIndices: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ConstraintSystem {
    separations: std.ArrayListUnmanaged(SeparationConstraint),
    alignments: std.ArrayListUnmanaged(AlignmentConstraint),
    boundaryBox: BoundingBox?,
    fn init(): ConstraintSystem;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addSeparation(_: auto, allocator: std.mem.Allocator, axis: ConstraintAxis, leftIdx: usize, rightIdx: usize, gap: f64, equality: bool): !void;
    fn addAlignment(_: auto, allocator: std.mem.Allocator, axis: ConstraintAxis, indices: &[]usize): !void;
    fn solve(store: &mut GraphStore, maxIterations: usize, tol: f64): f64;
}

export fn removeNodeOverlaps(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, padding: f64, maxIterations: usize): !usize;
export class TreemapLayoutOptions {
    bounds: LayoutBounds,
    padding: f64,
    setNodeSizes: bool,
}

export fn runTreemapLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: TreemapLayoutOptions): !LayoutRunStats;
export fn runCirclePackingLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, bounds: LayoutBounds, padding: f64): !LayoutRunStats;
export fn buildGabrielEdges(allocator: std.mem.Allocator, store: &mut GraphStore): !usize;
export fn buildRelativeNeighborhoodEdges(allocator: std.mem.Allocator, store: &mut GraphStore): !usize;
export class ProcrustesTransform {
    rotationRad: f64,
    scale: f64,
    translateX: f64,
    translateY: f64,
    rmsError: f64,
    fn apply(p: Point): Point;
}

export fn procrustesAlign2D(source: &[]Point, target: &[]Point, allowScaling: bool): ProcrustesTransform;
export fn mentalMapDrift(before: &[]Point, after: &[]Point): f64;
export class SpiralLayoutOptions {
    bounds: LayoutBounds,
    startRadius: f64,
    spacing: f64,
    clockwise: bool,
}

export fn runSpiralLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: SpiralLayoutOptions): !LayoutRunStats;
export class HexGridOptions {
    bounds: LayoutBounds,
    hexRadius: f64,
    cols: usize?,
}

export fn runHexGridLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: HexGridOptions): !LayoutRunStats;
export fn runArcDiagramLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, bounds: LayoutBounds, spacing: f64, horizontal: bool): !LayoutRunStats;
export fn runBipartiteLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, bounds: LayoutBounds, columnGap: f64, rowSpacing: f64): !LayoutRunStats;
export class CompoundRelaxOptions {
    iterations: usize,
    padding: f64,
    pullStrength: f64,
    siblingRepulsion: f64,
}

export fn relaxCompoundLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: CompoundRelaxOptions): !usize;
export fn applyLayoutTransition(store: &mut GraphStore, fromSnap: &GraphSnapshot, toSnap: &GraphSnapshot, progress: f64, easing: EasingSpec);
export class HivePlotOptions {
    bounds: LayoutBounds,
    numAxes: usize,
    innerRadius: f64,
    outerRadius: f64,
}

export fn runHivePlotLayout(allocator: std.mem.Allocator, store: &mut GraphStore, scope: &Collection, opts: HivePlotOptions): !LayoutRunStats;
export fn polarToCartesian(center: Point, radius: f64, angleRad: f64): Point;
export class PolarCoord {
    radius: f64,
    angleRad: f64,
}

export fn cartesianToPolar(center: Point, p: Point): PolarCoord;
export enum SelectionType {
    Single,
    Additive
}

export class Viewport {
    zoomLevel: f64,
    minZoomLevel: f64,
    maxZoomLevel: f64,
    panPos: Point,
    widthPx: f64,
    heightPx: f64,
    zoomingEnabled: bool,
    userZoomingEnabled: bool,
    panningEnabled: bool,
    userPanningEnabled: bool,
    boxSelectionEnabled: bool,
    selectionType: SelectionType,
    autolock: bool,
    autoungrabify: bool,
    autounselectify: bool,
    fn init(width: f64, height: f64): Viewport;
    fn setZoom(_: auto, level: f64, renderedCenter: Point?): bool;
    fn setPan(_: auto, p: Point): bool;
    fn panBy(_: auto, delta: Point): bool;
    fn reset(_: auto): bool;
    fn fitBox(_: auto, bb: BoundingBox, padding: f64): bool;
    fn centerBox(_: auto, bb: BoundingBox): bool;
    fn resize(_: auto, width: f64, height: f64);
    fn extent(): BoundingBox;
    fn modelToRendered(p: Point): Point;
    fn renderedToModel(p: Point): Point;
}

export fn exportCytoscapeJson(allocator: std.mem.Allocator, store: &GraphStore, viewport: Viewport): ![]u8;
export fn exportDot(allocator: std.mem.Allocator, store: &GraphStore, directed: bool): ![]u8;
export fn exportGraphML(allocator: std.mem.Allocator, store: &GraphStore, directed: bool): ![]u8;
export fn parseJson(allocator: std.mem.Allocator, src: &[]u8): !Value;
export fn importCytoscapeJson(allocator: std.mem.Allocator, store: &mut GraphStore, viewport: &mut Viewport, jsonStr: &[]u8): !usize;
export fn exportGexf(allocator: std.mem.Allocator, store: &GraphStore, directed: bool): ![]u8;
export fn exportEdgeListCsv(allocator: std.mem.Allocator, store: &GraphStore): ![]u8;
export fn importEdgeListCsv(allocator: std.mem.Allocator, store: &mut GraphStore, csv: &[]u8): !usize;
export fn importDot(allocator: std.mem.Allocator, store: &mut GraphStore, dotSrc: &[]u8): !usize;
export fn exportMermaid(allocator: std.mem.Allocator, store: &GraphStore, leftToRight: bool): ![]u8;
export fn exportPajek(allocator: std.mem.Allocator, store: &GraphStore, directed: bool): ![]u8;
export enum ValidationIssueKind {
    DanglingSource,
    DanglingTarget,
    RemovedEndpoint,
    InvalidPosition,
    CompoundCycle,
    SelfParent,
    EmptyId
}

export class GraphValidationIssue {
    elemIdx: usize,
    kind: ValidationIssueKind,
}

export class GraphValidationReport {
    issues: std.ArrayListUnmanaged(GraphValidationIssue),
    fn init(): GraphValidationReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isHealthy(): bool;
}

export fn validateGraphStore(allocator: std.mem.Allocator, store: &GraphStore): !GraphValidationReport;
export class PositionSnapshotEntry {
    elemIdx: usize,
    position: Point,
    selected: bool,
    locked: bool,
}

export class GraphSnapshot {
    entries: std.ArrayListUnmanaged(PositionSnapshotEntry),
    label: []u8,
    fn capture(allocator: std.mem.Allocator, store: &GraphStore, label: &[]u8): !GraphSnapshot;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn restore(store: &mut GraphStore): usize;
    fn interpolateTo(store: &mut GraphStore, target: &GraphSnapshot, t: f64);
}

export fn levenshteinDistance(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): !usize;
export fn normalizedSimilarity(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): !f64;
export class SearchHit {
    elemIdx: usize,
    score: f64,
}

export fn searchElements(allocator: std.mem.Allocator, store: &GraphStore, query: &[]u8, minScore: f64, maxResults: usize): !std.ArrayListUnmanaged(SearchHit);
export fn encodeGraphBinary(allocator: std.mem.Allocator, store: &GraphStore): ![]u8;
export fn decodeGraphBinary(allocator: std.mem.Allocator, store: &mut GraphStore, data: &[]u8): !usize;
export fn exportMatrixMarket(allocator: std.mem.Allocator, store: &GraphStore): ![]u8;
export fn copySubgraph(allocator: std.mem.Allocator, src: &GraphStore, scope: &Collection, dst: &mut GraphStore): !usize;
export fn buildComplementGraph(allocator: std.mem.Allocator, src: &GraphStore, scope: &Collection, dst: &mut GraphStore): !usize;
export fn buildLineGraph(allocator: std.mem.Allocator, src: &GraphStore, scope: &Collection, dst: &mut GraphStore): !usize;
export fn contractNodes(allocator: std.mem.Allocator, store: &mut GraphStore, toMerge: &Collection, superId: &[]u8): !usize;
export class DegreeDistribution {
    counts: []usize,
    maxDegree: usize,
    shannonEntropy: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeDegreeDistribution(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !DegreeDistribution;
export class PathDistanceStats {
    wienerIndex: f64,
    averageShortestPathLength: f64,
    globalEfficiency: f64,
    reachablePairs: usize,
}

export fn computePathDistanceStats(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, directed: bool): !PathDistanceStats;
export class NumericFieldStats {
    count: usize,
    sum: f64,
    mean: f64,
    min: f64,
    max: f64,
    variance: f64,
    stdDev: f64,
}

export fn aggregateNumericField(store: &GraphStore, col: &Collection, field: &[]u8): NumericFieldStats;
export fn normalizeDataField(allocator: std.mem.Allocator, store: &mut GraphStore, col: &Collection, srcField: &[]u8, dstField: &[]u8): !usize;
export fn buildAutoMapDataCss(allocator: std.mem.Allocator, store: &GraphStore, col: &Collection, selectorStr: &[]u8, cssProp: &[]u8, dataField: &[]u8, outMinStr: &[]u8, outMaxStr: &[]u8): ![]u8;
export class CytoscapeOptions {
    width: f64,
    height: f64,
    headless: bool,
    styleCss: &[]u8,
    zoom: f64,
    pan: Point,
    minZoom: f64,
    maxZoom: f64,
    zoomingEnabled: bool,
    panningEnabled: bool,
    boxSelectionEnabled: bool,
}

export class Cytoscape {
    allocator: std.mem.Allocator,
    store: GraphStore,
    stylesheet: StyleSheet,
    emitter: CyEventEmitter,
    animations: AnimationManager,
    viewport: Viewport,
    renderer: RendererBase,
    coreData: PropertyMap,
    coreScratch: PropertyMap,
    mounted: bool,
    isDestroyed: bool,
    fn init(allocator: std.mem.Allocator, opts: CytoscapeOptions): !Cytoscape;
    fn deinit(_: auto);
    fn version(): &[]u8;
    fn headless(): bool;
    fn mount(_: auto);
    fn unmount(_: auto);
    fn destroyed(): bool;
    fn destroy(_: auto);
    fn addNode(_: auto, id: &[]u8, pos: Point): !usize;
    fn addChildNode(_: auto, id: &[]u8, parentId: &[]u8, pos: Point, classes: &[]u8): !usize;
    fn addEdge(_: auto, id: &[]u8, sourceId: &[]u8, targetId: &[]u8): !usize;
    fn add(_: auto, spec: ElementSpec): !usize;
    fn removeById(_: auto, id: &[]u8): bool;
    fn restoreByIdx(_: auto, idx: usize): !bool;
    fn getElementById(id: &[]u8): usize?;
    fn elements(): !Collection;
    fn nodes(): !Collection;
    fn edges(): !Collection;
    fn filter(selectorStr: &[]u8): !Collection;
    fn nodeCount(): usize;
    fn edgeCount(): usize;
    fn startBatch(_: auto);
    fn endBatch(_: auto);
    fn setStyleCss(_: auto, css: &[]u8): !void;
    fn updateStyle(_: auto): !void;
    fn zoom(): f64;
    fn setZoom(_: auto, level: f64): bool;
    fn pan(): Point;
    fn setPan(_: auto, p: Point): bool;
    fn fit(_: auto, padding: f64): !bool;
    fn center(_: auto): !bool;
    fn reset(_: auto): bool;
    fn on(_: auto, eventsStr: &[]u8, cb: EventCallback?, ctx: usize): !u64;
    fn one(_: auto, eventsStr: &[]u8, cb: EventCallback?, ctx: usize): !u64;
    fn off(_: auto, eventsStr: &[]u8): !usize;
    fn emit(_: auto, eventSpec: &[]u8): !usize;
    fn animateNode(_: auto, nodeIdx: usize, opts: AnimationOptions): !u64;
    fn stepAnimations(_: auto, deltaMs: f64): usize;
    fn layoutNull(_: auto): !LayoutRunStats;
    fn layoutPreset(_: auto, opts: PresetLayoutOptions): !LayoutRunStats;
    fn layoutRandom(_: auto, opts: RandomLayoutOptions): !LayoutRunStats;
    fn layoutGrid(_: auto, opts: GridLayoutOptions): !LayoutRunStats;
    fn layoutCircle(_: auto, opts: CircleLayoutOptions): !LayoutRunStats;
    fn layoutConcentric(_: auto, opts: ConcentricLayoutOptions): !LayoutRunStats;
    fn layoutBreadthfirst(_: auto, opts: BreadthfirstLayoutOptions): !LayoutRunStats;
    fn layoutCose(_: auto, opts: CoseLayoutOptions): !LayoutRunStats;
    fn json(): ![]u8;
    fn toDot(directed: bool): ![]u8;
    fn toGraphML(directed: bool): ![]u8;
    fn renderCommands(): !DrawCommandList;
    fn toSvg(padding: f64): ![]u8;
    fn hitTest(x: f64, y: f64): !HitTestResult;
}

export class GeneratorStats {
    nodesCreated: usize,
    edgesCreated: usize,
}

export fn generateCompleteGraph(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, radius: f64): !GeneratorStats;
export fn generateCycleGraph(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, radius: f64): !GeneratorStats;
export fn generatePathGraph(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, spacing: f64): !GeneratorStats;
export fn generateStarGraph(allocator: std.mem.Allocator, store: &mut GraphStore, totalNodes: usize, radius: f64): !GeneratorStats;
export fn generateWheelGraph(allocator: std.mem.Allocator, store: &mut GraphStore, totalNodes: usize, radius: f64): !GeneratorStats;
export fn generateGridGraph(allocator: std.mem.Allocator, store: &mut GraphStore, rows: usize, cols: usize, spacing: f64): !GeneratorStats;
export fn generateCompleteBipartite(allocator: std.mem.Allocator, store: &mut GraphStore, m: usize, n: usize, spacing: f64): !GeneratorStats;
export fn generateBalancedTree(allocator: std.mem.Allocator, store: &mut GraphStore, branching: usize, depth: usize): !GeneratorStats;
export fn generateErdosRenyi(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, prob: f64, seed: u64): !GeneratorStats;
export fn generateBarabasiAlbert(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, mIn: usize, seed: u64): !GeneratorStats;
export fn generateWattsStrogatz(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, kIn: usize, beta: f64, seed: u64): !GeneratorStats;
export fn generateRandomGeometric(allocator: std.mem.Allocator, store: &mut GraphStore, n: usize, side: f64, radius: f64, seed: u64): !GeneratorStats;
export class GraphSummary {
    nodeCount: usize,
    edgeCount: usize,
    componentCount: usize,
    density: f64,
    avgDegree: f64,
    minDegree: usize,
    maxDegree: usize,
    triangleCount: usize,
    avgClustering: f64,
    selfLoopCount: usize,
    compoundParentCount: usize,
}

export fn summarizeGraph(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection): !GraphSummary;
export fn extractEgoNetwork(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, centerIdx: usize, maxHops: usize, directed: bool): !Collection;
export class GraphDiff {
    addedIds: std.ArrayListUnmanaged([]u8),
    removedIds: std.ArrayListUnmanaged([]u8),
    commonCount: usize,
    fn init(): GraphDiff;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isIdentical(): bool;
}

export fn diffGraphs(allocator: std.mem.Allocator, before: &GraphStore, after: &GraphStore): !GraphDiff;
export enum ExtensionType {
    Core,
    Collection,
    Layout,
    Renderer
}

export class ExtensionEntry {
    extType: ExtensionType,
    name: []u8,
    version: []u8,
    handlerPtr: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExtensionRegistry {
    entries: std.ArrayListUnmanaged(ExtensionEntry),
    fn init(): ExtensionRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, extType: ExtensionType, name: &[]u8, version: &[]u8, handlerPtr: usize): !void;
    fn has(extType: ExtensionType, name: &[]u8): bool;
    fn lookup(extType: ExtensionType, name: &[]u8): usize?;
    fn count(): usize;
}

export fn compareById(store: &GraphStore, aIdx: usize, bIdx: usize): i32;
export fn compareByPositionX(store: &GraphStore, aIdx: usize, bIdx: usize): i32;
export fn compareByPositionY(store: &GraphStore, aIdx: usize, bIdx: usize): i32;
export fn compareByDegreeDesc(store: &GraphStore, aIdx: usize, bIdx: usize): i32;
export fn compareByDataField(store: &GraphStore, aIdx: usize, bIdx: usize, field: &[]u8): i32;
export enum UndoActionKind {
    MoveNode,
    ToggleSelect,
    RemoveElement
}

export class UndoEntry {
    kind: UndoActionKind,
    elemIdx: usize,
    oldPos: Point,
    newPos: Point,
    oldBool: bool,
    newBool: bool,
}

export class UndoHistory {
    undoStack: std.ArrayListUnmanaged(UndoEntry),
    redoStack: std.ArrayListUnmanaged(UndoEntry),
    maxDepth: usize,
    fn init(maxDepth: usize): UndoHistory;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, entry: UndoEntry): !void;
    fn canUndo(): bool;
    fn canRedo(): bool;
    fn undo(_: auto, allocator: std.mem.Allocator, store: &mut GraphStore): !bool;
    fn redo(_: auto, allocator: std.mem.Allocator, store: &mut GraphStore): !bool;
}

export enum NodeShapeKind {
    Ellipse,
    Triangle,
    RoundTriangle,
    Rectangle,
    RoundRectangle,
    BottomRoundRectangle,
    CutRectangle,
    Barrel,
    Rhomboid,
    Diamond,
    RoundDiamond,
    Pentagon,
    RoundPentagon,
    Hexagon,
    RoundHexagon,
    ConcaveHexagon,
    Heptagon,
    RoundHeptagon,
    Octagon,
    RoundOctagon,
    Star,
    Tag,
    RoundTag,
    Vee,
    Polygon
}

export fn parseNodeShapeKind(name: &[]u8): NodeShapeKind;
export fn nodeShapeName(kind: NodeShapeKind): &[]u8;
export fn generateRegularPolygon(allocator: std.mem.Allocator, sides: usize, startAngle: f64): ![]Point;
export fn getShapeNormalizedPolygon(allocator: std.mem.Allocator, kind: NodeShapeKind): ![]Point;
export fn getRoundRectangleRadius(w: f64, h: f64): f64;
export fn checkPointInNodeShape(allocator: std.mem.Allocator, kind: NodeShapeKind, x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64, cornerRadius: f64): !bool;
export fn intersectLineNodeShape(allocator: std.mem.Allocator, kind: NodeShapeKind, x: f64, y: f64, cx: f64, cy: f64, w: f64, h: f64, padding: f64, cornerRadius: f64): !Point;
export fn nodeShapeSvgPath(allocator: std.mem.Allocator, kind: NodeShapeKind, cx: f64, cy: f64, w: f64, h: f64, cornerRadius: f64): ![]u8;
export enum ArrowShapeKind {
    None,
    Triangle,
    TriangleTee,
    CircleTriangle,
    TriangleCross,
    TriangleBackcurve,
    Vee,
    Tee,
    Square,
    Circle,
    Diamond,
    Chevron
}

export fn parseArrowShapeKind(name: &[]u8): ArrowShapeKind;
export fn getArrowWidth(edgeWidth: f64, scale: f64): f64;
export fn arrowGapFactor(kind: ArrowShapeKind): f64;
export fn arrowCanonicalPolygon(allocator: std.mem.Allocator, kind: ArrowShapeKind): ![]Point;
export fn transformArrowPolygon(allocator: std.mem.Allocator, kind: ArrowShapeKind, tip: Point, angleRad: f64, size: f64): ![]Point;
export fn collideArrowShape(allocator: std.mem.Allocator, kind: ArrowShapeKind, p: Point, tip: Point, angleRad: f64, size: f64): !bool;
export fn arrowSvgPath(allocator: std.mem.Allocator, kind: ArrowShapeKind, tip: Point, angleRad: f64, size: f64): ![]u8;
export enum CurveStyleKind {
    Straight,
    Haystack,
    Bezier,
    UnbundledBezier,
    Segments,
    Taxi,
    Loop
}

export fn parseCurveStyleKind(name: &[]u8, isLoop: bool): CurveStyleKind;
export class EdgeGeometry {
    curveKind: CurveStyleKind,
    startPoint: Point,
    endPoint: Point,
    controlPoints: std.ArrayListUnmanaged(Point),
    midpoint: Point,
    sourceAngle: f64,
    targetAngle: f64,
    boundingBox: BoundingBox,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn computeEdgeGeometry(allocator: std.mem.Allocator, store: &GraphStore, edgeIdx: usize, parallelIndex: i32, parallelCount: i32): !EdgeGeometry;
export fn hitTestEdgeGeometry(geom: &EdgeGeometry, p: Point, threshold: f64): bool;
export fn computeNodeLabelPosition(store: &GraphStore, nodeIdx: usize): Point;
export class HitTestResult {
    elementIdx: usize?,
    isNode: bool,
    isEdge: bool,
}

export class RendererBase {
    headless: bool,
    redrawCount: usize,
    dirty: bool,
    grabbedNodeIdx: usize?,
    dragStartModel: Point,
    hoverElementIdx: usize?,
    fn init(headless: bool): RendererBase;
    fn invalidate(_: auto);
    fn notifyRedraw(_: auto);
    fn findNearestElement(allocator: std.mem.Allocator, store: &GraphStore, x: f64, y: f64): !HitTestResult;
    fn findElementsInBox(allocator: std.mem.Allocator, store: &GraphStore, box: BoundingBox): !Collection;
    fn startGrab(_: auto, store: &mut GraphStore, nodeIdx: usize, pos: Point): bool;
    fn dragMove(_: auto, store: &mut GraphStore, newModelPos: Point): bool;
    fn endGrab(_: auto, store: &mut GraphStore): bool;
}

export enum DrawOpKind {
    Save,
    Restore,
    Translate,
    Scale,
    BeginPath,
    ClosePath,
    MoveTo,
    LineTo,
    QuadraticCurveTo,
    BezierCurveTo,
    Ellipse,
    Rect,
    Fill,
    Stroke,
    FillText,
    SetFillStyle,
    SetStrokeStyle,
    SetLineWidth,
    SetAlpha
}

export class DrawCommand {
    kind: DrawOpKind,
    x: f64,
    y: f64,
    x2: f64,
    y2: f64,
    x3: f64,
    y3: f64,
    value: f64,
    color: RgbaColor,
    text: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DrawCommandList {
    commands: std.ArrayListUnmanaged(DrawCommand),
    fn init(): DrawCommandList;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn push(_: auto, allocator: std.mem.Allocator, cmd: DrawCommand): !void;
    fn countByKind(kind: DrawOpKind): usize;
}

export fn renderToDrawCommands(allocator: std.mem.Allocator, store: &GraphStore, zoom: f64, pan: Point): !DrawCommandList;
export fn renderToSvg(allocator: std.mem.Allocator, store: &GraphStore, width: f64, height: f64, padding: f64): ![]u8;
export class SpatialEntry {
    id: usize,
    box: BoundingBox,
}

export class SpatialQueryResult {
    ids: std.ArrayListUnmanaged(usize),
    fn init(): SpatialQueryResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn contains(id: usize): bool;
}

export class SpatialBvh {
    entries: std.ArrayListUnmanaged(SpatialEntry),
    nodes: std.ArrayListUnmanaged(BvhNode),
    rootIdx: usize,
    maxLeafSize: usize,
    fn init(maxLeafSize: usize): SpatialBvh;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn addEntry(_: auto, allocator: std.mem.Allocator, id: usize, box: BoundingBox): !void;
    fn build(_: auto, allocator: std.mem.Allocator): !void;
    fn buildRecursive(_: auto, allocator: std.mem.Allocator, start: usize, end: usize): !usize;
    fn queryBox(allocator: std.mem.Allocator, qbox: BoundingBox): !SpatialQueryResult;
    fn queryPoint(allocator: std.mem.Allocator, x: f64, y: f64): !SpatialQueryResult;
    fn queryRadius(allocator: std.mem.Allocator, center: Point, radius: f64): !SpatialQueryResult;
    fn queryKNearest(allocator: std.mem.Allocator, target: Point, k: usize): !std.ArrayListUnmanaged(IndexedKey);
    fn queryRaySegment(allocator: std.mem.Allocator, p0: Point, p1: Point): !SpatialQueryResult;
    fn stats(): BvhStats;
    fn computeDepth(nodeIdx: usize): usize;
}

export class BvhStats {
    totalEntries: usize,
    totalNodes: usize,
    leafNodes: usize,
    internalNodes: usize,
    maxDepth: usize,
}

export fn boxPointSqDist(bb: BoundingBox, p: Point): f64;
export fn segmentIntersectsBox(p0: Point, p1: Point, bb: BoundingBox): bool;
export class SpatialHashGrid {
    cellSize: f64,
    buckets: std.ArrayListUnmanaged(GridBucket),
    fn init(cellSize: f64): SpatialHashGrid;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn cellCoord(val: f64): i32;
    fn findOrCreateBucket(_: auto, allocator: std.mem.Allocator, cx: i32, cy: i32): !usize;
    fn insertBox(_: auto, allocator: std.mem.Allocator, id: usize, bb: BoundingBox): !void;
    fn queryBox(allocator: std.mem.Allocator, bb: BoundingBox): !SpatialQueryResult;
}

export fn zoomToCacheLevel(zoom: f64): i32;
export fn cacheLevelToScale(level: i32): f64;
export class TextureCacheKey {
    elemIdx: usize,
    styleHash: u32,
    level: i32,
    fn eql(other: TextureCacheKey): bool;
    fn hash(): u32;
}

export class TextureCacheEntry {
    key: TextureCacheKey,
    widthPx: u32,
    heightPx: u32,
    modelBox: BoundingBox,
    lastUsedTick: u64,
    hitCount: u64,
    dirty: bool,
    byteSize: usize,
}

export class TextureCacheStats {
    entries: usize,
    hits: u64,
    misses: u64,
    evictions: u64,
    totalBytes: usize,
    maxBytes: usize,
}

export class ElementTextureCache {
    entries: std.ArrayListUnmanaged(TextureCacheEntry),
    maxBytes: usize,
    currentBytes: usize,
    tick: u64,
    hits: u64,
    misses: u64,
    evictions: u64,
    enabled: bool,
    fn init(maxBytes: usize): ElementTextureCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn lookup(_: auto, elemIdx: usize, styleHash: u32, zoom: f64): (&mut TextureCacheEntry)?;
    fn put(_: auto, allocator: std.mem.Allocator, elemIdx: usize, styleHash: u32, zoom: f64, modelBox: BoundingBox): !void;
    fn invalidateElement(_: auto, elemIdx: usize);
    fn purgeDirty(_: auto): usize;
    fn evictUntilWithinBudget(_: auto);
    fn stats(): TextureCacheStats;
}

export class CacheLayer {
    layerId: usize,
    zStart: usize,
    zEnd: usize,
    boundingBox: BoundingBox,
    dirty: bool,
    renderCount: usize,
    elementIds: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LayeredTextureCache {
    layers: std.ArrayListUnmanaged(CacheLayer),
    maxElementsPerLayer: usize,
    invalidationCount: usize,
    fn init(maxElementsPerLayer: usize): LayeredTextureCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn rebuildLayers(_: auto, allocator: std.mem.Allocator, zOrderedIds: &[]usize, boxes: &[]BoundingBox): !void;
    fn invalidateRegion(_: auto, dirtyRect: BoundingBox);
    fn invalidateElement(_: auto, elemId: usize);
    fn refreshVisibleLayers(_: auto, viewportBox: BoundingBox): usize;
    fn dirtyLayerCount(): usize;
}

export class AtlasRect {
    atlasId: usize,
    x: u32,
    y: u32,
    w: u32,
    h: u32,
    u0: f32,
    v0: f32,
    u1: f32,
    v1: f32,
}

export class TextureAtlasPage {
    id: usize,
    width: u32,
    height: u32,
    padding: u32,
    usedHeight: u32,
    allocatedArea: u64,
    shelves: std.ArrayListUnmanaged(AtlasShelf),
    fn init(id: usize, width: u32, height: u32, padding: u32): TextureAtlasPage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reset(_: auto);
    fn utilization(): f64;
    fn allocate(_: auto, allocator: std.mem.Allocator, w: u32, h: u32): !AtlasRect?;
    fn makeRect(x: u32, y: u32, w: u32, h: u32): AtlasRect;
}

export class TextureAtlasManager {
    pages: std.ArrayListUnmanaged(TextureAtlasPage),
    pageSize: u32,
    maxPages: usize,
    padding: u32,
    fn init(pageSize: u32, maxPages: usize): TextureAtlasManager;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn allocate(_: auto, allocator: std.mem.Allocator, w: u32, h: u32): !AtlasRect?;
    fn pageCount(): usize;
    fn averageUtilization(): f64;
}

export fn sdfCircle(px: f64, py: f64, r: f64): f64;
export fn sdfBox(px: f64, py: f64, bx: f64, by: f64): f64;
export fn sdfRoundBox(px: f64, py: f64, bx: f64, by: f64, r: f64): f64;
export fn sdfDiamond(px: f64, py: f64, bx: f64, by: f64): f64;
export fn sdfHexagon(px: f64, py: f64, r: f64): f64;
export fn evalNodeShapeSdf(kind: NodeShapeKind, px: f64, py: f64, w: f64, h: f64, cornerRadius: f64): f64;
export fn sdfAlphaCoverage(d: f64, aaWidth: f64): f64;
export class WebGlNodeInstance {
    x: f32,
    y: f32,
    w: f32,
    h: f32,
    color: [4]f32,
    borderColor: [4]f32,
    borderWidth: f32,
    shapeCode: u32,
    atlasRect: AtlasRect,
}

export class WebGlEdgeInstance {
    x1: f32,
    y1: f32,
    cx: f32,
    cy: f32,
    x2: f32,
    y2: f32,
    width: f32,
    color: [4]f32,
    isCurved: bool,
}

export class WebGlRenderBatch {
    nodes: std.ArrayListUnmanaged(WebGlNodeInstance),
    edges: std.ArrayListUnmanaged(WebGlEdgeInstance),
    projMatrix: [9]f32,
    drawCalls: usize,
    fn init(): WebGlRenderBatch;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn setViewportTransform(_: auto, width: f64, height: f64, zoom: f64, pan: Point);
    fn pushNode(_: auto, allocator: std.mem.Allocator, inst: WebGlNodeInstance): !void;
    fn pushEdge(_: auto, allocator: std.mem.Allocator, inst: WebGlEdgeInstance): !void;
    fn colorToFloat4(c: RgbaColor): [4]f32;
}

export enum TextWrapMode {
    None,
    Wrap,
    Ellipsis
}

export enum TextAlignH {
    Left,
    Center,
    Right
}

export enum TextAlignV {
    Top,
    Center,
    Bottom
}

export class TextStyleSpec {
    fontSize: f64,
    lineHeight: f64,
    wrapMode: TextWrapMode,
    maxWidth: f64,
    halign: TextAlignH,
    valign: TextAlignV,
    padding: f64,
    marginX: f64,
    marginY: f64,
    outlineWidth: f64,
    rotationRad: f64,
    autorotate: bool,
}

export class TextLine {
    text: []u8,
    width: f64,
    yOffset: f64,
}

export class LabelLayout {
    lines: std.ArrayListUnmanaged(TextLine),
    totalWidth: f64,
    totalHeight: f64,
    anchor: Point,
    rotationRad: f64,
    boundingBox: BoundingBox,
    fn init(): LabelLayout;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lineCount(): usize;
}

export fn parseTextWrapMode(s: &[]u8): TextWrapMode;
export fn measureTextWidth(text: &[]u8, fontSize: f64): f64;
export fn truncateWithEllipsis(allocator: std.mem.Allocator, text: &[]u8, fontSize: f64, maxWidth: f64): ![]u8;
export fn layoutLabelText(allocator: std.mem.Allocator, text: &[]u8, anchor: Point, spec: TextStyleSpec): !LabelLayout;
export fn normalizeAutorotateAngle(rawAngleRad: f64): f64;
export fn labelsOverlap(a: &LabelLayout, b: &LabelLayout, margin: f64): bool;
export enum PointerMode {
    Idle,
    Panning,
    DraggingNode,
    BoxSelecting,
    PinchZooming
}

export class PointerConfig {
    tapThresholdPx: f64,
    dblTapIntervalMs: i64,
    tapHoldDurationMs: i64,
    wheelSensitivity: f64,
    minPinchDistPx: f64,
}

export class InteractionController {
    mode: PointerMode,
    config: PointerConfig,
    pointerDown: bool,
    downRendered: Point,
    lastRendered: Point,
    downModel: Point,
    downTimeMs: i64,
    lastTapTimeMs: i64,
    lastTapElementIdx: usize?,
    downElementIdx: usize?,
    hoveredElementIdx: usize?,
    boxStartModel: Point,
    boxEndModel: Point,
    pinchStartDist: f64,
    pinchStartZoom: f64,
    shiftHeld: bool,
    ctrlHeld: bool,
    totalDragDistPx: f64,
    fn init(): InteractionController;
    fn onPointerDown(_: auto, allocator: std.mem.Allocator, store: &mut GraphStore, viewport: &mut Viewport, renderer: &mut RendererBase, emitter: &mut CyEventEmitter, rx: f64, ry: f64, timeMs: i64, shiftKey: bool, ctrlKey: bool): !void;
    fn onPointerMove(_: auto, allocator: std.mem.Allocator, store: &mut GraphStore, viewport: &mut Viewport, renderer: &mut RendererBase, emitter: &mut CyEventEmitter, rx: f64, ry: f64, timeMs: i64): !void;
    fn onPointerUp(_: auto, allocator: std.mem.Allocator, store: &mut GraphStore, viewport: &mut Viewport, renderer: &mut RendererBase, emitter: &mut CyEventEmitter, rx: f64, ry: f64, timeMs: i64): !void;
    fn onWheel(_: auto, allocator: std.mem.Allocator, viewport: &mut Viewport, renderer: &mut RendererBase, emitter: &mut CyEventEmitter, rx: f64, ry: f64, deltaY: f64, timeMs: i64): !bool;
    fn onPinchStart(_: auto, viewport: &Viewport, p1: Point, p2: Point);
    fn onPinchMove(_: auto, viewport: &mut Viewport, renderer: &mut RendererBase, p1: Point, p2: Point): bool;
    fn onPinchEnd(_: auto);
}

export class ParallelEdgeSlot {
    edgeIdx: usize,
    indexInBundle: i32,
    bundleSize: i32,
    reversed: bool,
}

export fn computeParallelEdgeSlots(allocator: std.mem.Allocator, store: &GraphStore): !std.ArrayListUnmanaged(ParallelEdgeSlot);
export fn haystackEndpointOffset(edgeIdx: usize, nodeW: f64, nodeH: f64, haystackRadius: f64): Point;
export fn computeSegmentBendPoints(allocator: std.mem.Allocator, srcPos: Point, tgtPos: Point, distances: &[]f64, weights: &[]f64): ![]Point;
export fn trimEndpointForArrow(tip: Point, toward: Point, arrowKind: ArrowShapeKind, edgeWidth: f64, arrowScale: f64): Point;
export class DashSegment {
    a: Point,
    b: Point,
}

export fn subdivideDashedSegment(allocator: std.mem.Allocator, p0: Point, p1: Point, dashPattern: &[]f64, dashOffset: f64): !std.ArrayListUnmanaged(DashSegment);
export fn sampleQuadraticEdge(allocator: std.mem.Allocator, p0: Point, cp: Point, p2: Point, steps: usize): ![]Point;
export class PieSliceSpec {
    percent: f64,
    color: RgbaColor,
    opacity: f64,
}

export class ComputedPieArc {
    startAngle: f64,
    endAngle: f64,
    color: RgbaColor,
    opacity: f64,
    radius: f64,
}

export fn computePieNodeArcs(allocator: std.mem.Allocator, slices: &[]PieSliceSpec, nodeWidth: f64, nodeHeight: f64, pieSizeRatio: f64, startAngleRad: f64): !std.ArrayListUnmanaged(ComputedPieArc);
export class ComputedStripeBand {
    rect: BoundingBox,
    color: RgbaColor,
    opacity: f64,
}

export fn computeStripeBands(allocator: std.mem.Allocator, stripes: &[]PieSliceSpec, cx: f64, cy: f64, w: f64, h: f64, vertical: bool): !std.ArrayListUnmanaged(ComputedStripeBand);
export enum BackgroundFitMode {
    None,
    Contain,
    Cover
}

export class ImagePlacement {
    dstX: f64,
    dstY: f64,
    dstW: f64,
    dstH: f64,
}

export fn computeBackgroundImagePlacement(nodeCx: f64, nodeCy: f64, nodeW: f64, nodeH: f64, imgW: f64, imgH: f64, fit: BackgroundFitMode, posXRatio: f64, posYRatio: f64): ImagePlacement;
export enum BorderPosition {
    Center,
    Inside,
    Outside
}

export class BorderGeometry {
    drawW: f64,
    drawH: f64,
    outerW: f64,
    outerH: f64,
}

export fn computeBorderGeometry(w: f64, h: f64, borderWidth: f64, pos: BorderPosition): BorderGeometry;
export fn applyBackgroundBlacken(c: RgbaColor, blacken: f64): RgbaColor;
export enum RenderPassKind {
    Background,
    Underlay,
    Edges,
    Nodes,
    Labels,
    Overlay,
    FxaaPostProcess
}

export class FxaaConfig {
    enabled: bool,
    edgeThresholdMin: f32,
    edgeThresholdMax: f32,
    subpixelQuality: f32,
    pixelRatio: f32,
}

export class WebGlRenderPass {
    kind: RenderPassKind,
    instanceCount: usize,
    enabled: bool,
    blendPremultiplied: bool,
}

export class WebGlPassPlanner {
    passes: std.ArrayListUnmanaged(WebGlRenderPass),
    fxaa: FxaaConfig,
    fn init(): WebGlPassPlanner;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn planStandardFrame(_: auto, allocator: std.mem.Allocator, nodeCount: usize, edgeCount: usize, labelCount: usize): !void;
    fn totalPasses(): usize;
}

export fn encodePickIdColor(elemIdx: usize): RgbaColor;
export fn decodePickIdColor(c: RgbaColor): usize?;
export class RgbaCanvas {
    width: u32,
    height: u32,
    pixels: []u8,
    fn init(allocator: std.mem.Allocator, width: u32, height: u32, bg: RgbaColor): !RgbaCanvas;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, bg: RgbaColor);
    fn getPixel(x: i32, y: i32): RgbaColor;
    fn blendPixel(_: auto, x: i32, y: i32, fg: RgbaColor);
    fn drawLine(_: auto, p0: Point, p1: Point, lineWidth: f64, color: RgbaColor);
    fn drawSdfNode(_: auto, shapeName: &[]u8, cx: f64, cy: f64, w: f64, h: f64, cornerRadius: f64, fillColor: RgbaColor, borderWidth: f64, borderColor: RgbaColor);
    fn toPpm(allocator: std.mem.Allocator): ![]u8;
}

export fn rasterizeGraph(allocator: std.mem.Allocator, store: &GraphStore, width: u32, height: u32, zoom: f64, pan: Point, bg: RgbaColor): !RgbaCanvas;
export fn drawBitmapText(canvas: &mut RgbaCanvas, x: i32, y: i32, text: &[]u8, scale: u32, color: RgbaColor);
export fn drawBackgroundGrid(canvas: &mut RgbaCanvas, spacingPx: i32, color: RgbaColor);
export fn drawColorBarLegend(canvas: &mut RgbaCanvas, x: i32, y: i32, w: i32, h: i32, cStart: RgbaColor, cEnd: RgbaColor);
export class SvgAttr {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SvgElement {
    tag: []u8,
    attrs: std.ArrayListUnmanaged(SvgAttr),
    textContent: []u8,
    children: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SvgDocument {
    nodes: std.ArrayListUnmanaged(SvgElement),
    rootIdx: usize,
    fn init(allocator: std.mem.Allocator, width: f64, height: f64, viewBox: &[]u8): !SvgDocument;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn createElement(_: auto, allocator: std.mem.Allocator, tag: &[]u8): !usize;
    fn appendChild(_: auto, allocator: std.mem.Allocator, parentIdx: usize, childIdx: usize): !void;
    fn setAttr(_: auto, allocator: std.mem.Allocator, nodeIdx: usize, name: &[]u8, value: &[]u8): !void;
    fn setText(_: auto, allocator: std.mem.Allocator, nodeIdx: usize, text: &[]u8): !void;
    fn addArrowMarker(_: auto, allocator: std.mem.Allocator, defsIdx: usize, markerId: &[]u8, colorHex: &[]u8): !usize;
    fn serialize(allocator: std.mem.Allocator): ![]u8;
    fn serializeNode(allocator: std.mem.Allocator, nodeIdx: usize, indent: usize, out: &mut std.ArrayListUnmanaged(u8)): !void;
}

export enum AlignMode {
    Left,
    CenterX,
    Right,
    Top,
    CenterY,
    Bottom
}

export fn snapPointToGrid(p: Point, gridSpacing: f64): Point;
export fn snapCollectionToGrid(store: &mut GraphStore, col: &Collection, gridSpacing: f64);
export fn alignNodes(store: &mut GraphStore, col: &Collection, mode: AlignMode);
export fn distributeNodes(allocator: std.mem.Allocator, store: &mut GraphStore, col: &Collection, horizontal: bool): !void;
export class SnapGuideResult {
    snappedPos: Point,
    snappedX: bool,
    snappedY: bool,
    guideX: f64,
    guideY: f64,
}

export fn computeSmartGuides(store: &GraphStore, movingNodeIdx: usize, proposedPos: Point, threshold: f64): SnapGuideResult;
export class MinimapProjection {
    thumbWidth: f64,
    thumbHeight: f64,
    graphBounds: BoundingBox,
    scale: f64,
    offsetX: f64,
    offsetY: f64,
    fn init(graphBounds: BoundingBox, thumbW: f64, thumbH: f64, pad: f64): MinimapProjection;
    fn modelToThumb(p: Point): Point;
    fn viewportExtentToThumbRect(extent: BoundingBox): BoundingBox;
}

export enum LabelAnchorSlot {
    Top,
    Bottom,
    Right,
    Left,
    TopRight,
    TopLeft,
    BottomRight,
    BottomLeft
}

export class PlacedLabel {
    nodeIdx: usize,
    slot: LabelAnchorSlot,
    box: BoundingBox,
    hidden: bool,
}

export fn placeLabelsWithoutOverlap(allocator: std.mem.Allocator, store: &GraphStore, scope: &Collection, margin: f64, hideOnConflict: bool): !std.ArrayListUnmanaged(PlacedLabel);
export fn frustumCullElements(allocator: std.mem.Allocator, store: &GraphStore, viewportExtent: BoundingBox, marginModel: f64): !Collection;
export class GradientStop {
    offset: f64,
    color: RgbaColor,
}

export class LinearGradient {
    stops: std.ArrayListUnmanaged(GradientStop),
    fn init(): LinearGradient;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addStop(_: auto, allocator: std.mem.Allocator, offset: f64, color: RgbaColor): !void;
    fn sample(tIn: f64): RgbaColor;
}

export class OverlayHalo {
    bounds: BoundingBox,
    color: RgbaColor,
    cornerRadius: f64,
}

export fn computeNodeOverlayHalo(center: Point, w: f64, h: f64, padding: f64, color: RgbaColor, opacity: f64): OverlayHalo;
export class CurvedGlyphPlacement {
    ch: u8,
    position: Point,
    angleRad: f64,
}

export fn placeTextAlongQuadraticEdge(allocator: std.mem.Allocator, text: &[]u8, p0: Point, cp: Point, p2: Point): !std.ArrayListUnmanaged(CurvedGlyphPlacement);
export fn boundingBoxHandles(bb: BoundingBox): [8]Point;
export class SceneRenderStats {
    visibleNodes: usize,
    visibleEdges: usize,
    hiddenElements: usize,
    totalDrawCommands: usize,
    fillCommands: usize,
    strokeCommands: usize,
    textCommands: usize,
    sceneBounds: BoundingBox,
    nodeAreaRatio: f64,
}

export fn analyzeRenderScene(store: &GraphStore, cmds: &DrawCommandList): SceneRenderStats;
export class ExportTile {
    row: usize,
    col: usize,
    modelBox: BoundingBox,
}

export fn planExportTiles(allocator: std.mem.Allocator, sceneBounds: BoundingBox, tileWidth: f64, tileHeight: f64, overlap: f64): !std.ArrayListUnmanaged(ExportTile);
export enum PathCmdKind {
    MoveTo,
    LineTo,
    QuadTo,
    CubicTo,
    Close
}

export class PathCmd {
    kind: PathCmdKind,
    p1: Point,
    p2: Point,
    p3: Point,
}

export class Path2D {
    commands: std.ArrayListUnmanaged(PathCmd),
    fn init(): Path2D;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn moveTo(_: auto, allocator: std.mem.Allocator, x: f64, y: f64): !void;
    fn lineTo(_: auto, allocator: std.mem.Allocator, x: f64, y: f64): !void;
    fn quadTo(_: auto, allocator: std.mem.Allocator, cx: f64, cy: f64, x: f64, y: f64): !void;
    fn cubicTo(_: auto, allocator: std.mem.Allocator, c1x: f64, c1y: f64, c2x: f64, c2y: f64, x: f64, y: f64): !void;
    fn close(_: auto, allocator: std.mem.Allocator): !void;
    fn addRect(_: auto, allocator: std.mem.Allocator, x: f64, y: f64, w: f64, h: f64): !void;
    fn addPolygon(_: auto, allocator: std.mem.Allocator, pts: &[]Point): !void;
    fn addCircle(_: auto, allocator: std.mem.Allocator, cx: f64, cy: f64, r: f64, segments: usize): !void;
    fn transform(_: auto, mat: Matrix2D);
    fn flatten(allocator: std.mem.Allocator, curveSteps: usize): ![]Point;
    fn boundingBox(): BoundingBox;
    fn toSvgPathD(allocator: std.mem.Allocator): ![]u8;
}

