// Type definitions for CP

export error SvgError { UnexpectedEndOfStream, UnexpectedData, InvalidValue, InvalidIdent, InvalidChar, InvalidString, InvalidNumber }

export enum ParseErrorKind {
    UnexpectedEndOfStream,
    UnexpectedData,
    InvalidValue,
    InvalidIdent,
    InvalidChar,
    InvalidString,
    InvalidNumber
}

export class ParseError {
    kind: ParseErrorKind,
    pos: usize,
    actual_char: u8,
    expected_char: u8,
    actual_str: &[]u8,
    expected_str: &[]u8,
    fn unexpectedEndOfStream(): ParseError;
    fn unexpectedData(pos: usize): ParseError;
    fn invalidValue(): ParseError;
    fn invalidIdent(): ParseError;
    fn invalidChar(actual: u8, expected: u8, pos: usize): ParseError;
    fn invalidString(actual: &[]u8, expected: &[]u8, pos: usize): ParseError;
    fn invalidNumber(pos: usize): ParseError;
    fn description(): &[]u8;
    fn toDisplayString(alloc: std.mem.Allocator): ![]u8;
}

export fn isSign(b: u8): bool;
export fn isDigit(b: u8): bool;
export fn isHexDigit(b: u8): bool;
export fn isSpace(b: u8): bool;
export fn isAsciiIdent(b: u8): bool;
export fn isNonAsciiIdent(cp: u21): bool;
export fn isNameStart(cp: u21): bool;
export fn isNameChar(cp: u21): bool;
export class DecodedChar {
    cp: u21,
    len: usize,
}

export fn decodeUtf8At(text: &[]u8, pos: usize): DecodedChar?;
export class Stream {
    text: &[]u8,
    cursor: usize,
    fn from(text: &[]u8): Stream;
    fn pos(): usize;
    fn calcCharPos(): usize;
    fn calcCharPosAt(byte_pos: usize): usize;
    fn jumpToEnd(_: auto);
    fn atEnd(): bool;
    fn currByte(): !u8;
    fn currByteUnchecked(): u8;
    fn isCurrByteEq(c: u8): bool;
    fn nextByte(): !u8;
    fn advance(_: auto, n: usize);
    fn skipSpaces(_: auto);
    fn startsWith(prefix: &[]u8): bool;
    fn consumeByte(_: auto, c: u8): !void;
    fn parseIdent(_: auto): !&[]u8;
    fn consumeAsciiIdent(_: auto): &[]u8;
    fn parseQuotedString(_: auto): !&[]u8;
    fn consumeString(_: auto, expected: &[]u8): !void;
    fn consumeBytesWhile(_: auto, pred: (u8) => bool): &[]u8;
    fn consumeUntilByte(_: auto, stop_byte: u8): &[]u8;
    fn consumeUntilSpaceOrRParen(_: auto): &[]u8;
    fn sliceBack(start_pos: usize): &[]u8;
    fn sliceTail(): &[]u8;
    fn skipDigits(_: auto);
    fn parseListSeparator(_: auto);
    fn parseNumber(_: auto): !f64;
    fn parseNumberImpl(_: auto): !f64;
    fn parseListNumber(_: auto): !f64;
    fn parseNumberOrPercent(_: auto): !f64;
    fn parseListNumberOrPercent(_: auto): !f64;
}

export class Number {
    value: f64,
    fn fromStr(text: &[]u8): !Number;
}

export class NumberListParser {
    stream: Stream,
    fn from(text: &[]u8): NumberListParser;
    fn next(_: auto): !f64?;
}

export enum AngleUnit {
    Degrees,
    Gradians,
    Radians,
    Turns
}

export class Angle {
    number: f64,
    unit: AngleUnit,
    fn new(number: f64, unit: AngleUnit): Angle;
    fn toDegrees(): f64;
    fn fromStr(text: &[]u8): !Angle;
    fn eql(other: Angle): bool;
}

export fn parseAngle(s: &mut Stream): !Angle;
export fn parseListAngle(s: &mut Stream): !Angle;
export enum LengthUnit {
    None,
    Em,
    Ex,
    Px,
    In,
    Cm,
    Mm,
    Pt,
    Pc,
    Percent
}

export class Length {
    number: f64,
    unit: LengthUnit,
    fn new(number: f64, unit: LengthUnit): Length;
    fn newNumber(number: f64): Length;
    fn zero(): Length;
    fn default(): Length;
    fn fromStr(text: &[]u8): !Length;
    fn eql(other: Length): bool;
}

export fn parseLength(s: &mut Stream): !Length;
export fn parseListLength(s: &mut Stream): !Length;
export class LengthListParser {
    stream: Stream,
    fn from(text: &[]u8): LengthListParser;
    fn next(_: auto): !Length?;
}

export enum Align {
    None,
    XMinYMin,
    XMidYMin,
    XMaxYMin,
    XMinYMid,
    XMidYMid,
    XMaxYMid,
    XMinYMax,
    XMidYMax,
    XMaxYMax
}

export class AspectRatio {
    defer_flag: bool,
    alignment: Align,
    slice: bool,
    fn default(): AspectRatio;
    fn fromStr(text: &[]u8): !AspectRatio;
    fn eql(other: AspectRatio): bool;
}

export error ViewBoxError { InvalidNumber, InvalidSize }

export class ViewBox {
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    fn new(x: f64, y: f64, w: f64, h: f64): ViewBox;
    fn fromStr(text: &[]u8): !ViewBox;
    fn eql(other: ViewBox): bool;
}

export class Point {
    x: f64,
    y: f64,
    fn eql(other: Point): bool;
}

export class PointsParser {
    stream: Stream,
    fn from(text: &[]u8): PointsParser;
    fn next(_: auto): Point?;
}

export enum DirectionalPosition {
    Top,
    Center,
    Bottom,
    Right,
    Left
}

export fn parseDirectionalPosition(s: &mut Stream): !DirectionalPosition;
export class NamedColorEntry {
    name: &[]u8,
    red: u8,
    green: u8,
    blue: u8,
    alpha: u8,
}

export fn lookupNamedColor(name: &[]u8): NamedColorEntry?;
export class Color {
    red: u8,
    green: u8,
    blue: u8,
    alpha: u8,
    fn newRgb(red: u8, green: u8, blue: u8): Color;
    fn newRgba(red: u8, green: u8, blue: u8, alpha: u8): Color;
    fn newRgbF32(red: f32, green: f32, blue: f32): Color;
    fn black(): Color;
    fn white(): Color;
    fn gray(): Color;
    fn colorRed(): Color;
    fn colorGreen(): Color;
    fn colorBlue(): Color;
    fn fromStr(text: &[]u8): !Color;
    fn eql(other: Color): bool;
}

export fn tryParseColor(s: &mut Stream): Color?;
export fn parseColor(s: &mut Stream): !Color;
export class IRI {
    id: &[]u8,
    fn fromStr(text: &[]u8): !IRI;
    fn eql(other: IRI): bool;
}

export class FuncIRI {
    id: &[]u8,
    fn fromStr(text: &[]u8): !FuncIRI;
    fn eql(other: FuncIRI): bool;
}

export fn parseIri(s: &mut Stream): !&[]u8;
export fn parseFuncIri(s: &mut Stream): !&[]u8;
export enum PaintFallback {
    None,
    CurrentColor,
    Color
}

export class PaintFuncIri {
    link: &[]u8,
    fallback: PaintFallback?,
}

export enum Paint {
    None,
    Inherit,
    CurrentColor,
    Color,
    FuncIRI,
    ContextFill,
    ContextStroke
}

export enum PaintOrderKind {
    Fill,
    Stroke,
    Markers
}

export class PaintOrder {
    order: [3]PaintOrderKind,
    fn default(): PaintOrder;
    fn from(order: [3]PaintOrderKind): PaintOrder;
    fn fromStr(text: &[]u8): PaintOrder;
    fn eql(other: PaintOrder): bool;
}

export class BackgroundRegion {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

export enum EnableBackground {
    Accumulate,
    New,
    NewWithRegion
}

export enum FontFamily {
    Serif,
    SansSerif,
    Cursive,
    Fantasy,
    Monospace,
    Named
}

export fn freeFontFamilies(alloc: std.mem.Allocator, families: []FontFamily);
export fn parseFontFamilies(alloc: std.mem.Allocator, text: &[]u8): ![]FontFamily;
export fn parseFontFamiliesStream(alloc: std.mem.Allocator, s: &mut Stream): ![]FontFamily;
export class FontShorthand {
    font_style: (&[]u8)?,
    font_variant: (&[]u8)?,
    font_weight: (&[]u8)?,
    font_stretch: (&[]u8)?,
    font_size: &[]u8,
    font_family: &[]u8,
    fn fromStr(text: &[]u8): !FontShorthand;
}

export class Transform {
    a: f64,
    b: f64,
    c: f64,
    d: f64,
    e: f64,
    f: f64,
    fn new(a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): Transform;
    fn default(): Transform;
    fn multiply(rhs: Transform): Transform;
    fn fromStr(text: &[]u8): !Transform;
    fn eql(other: Transform): bool;
}

export class MatrixToken {
    a: f64,
    b: f64,
    c: f64,
    d: f64,
    e: f64,
    f: f64,
}

export class TranslateToken {
    tx: f64,
    ty: f64,
}

export class ScaleToken {
    sx: f64,
    sy: f64,
}

export class AngleToken {
    angle: f64,
}

export enum TransformListToken {
    Matrix,
    Translate,
    Scale,
    Rotate,
    SkewX,
    SkewY
}

export class TransformListParser {
    stream: Stream,
    rotate_ts: RotatePivot?,
    last_angle: f64?,
    fn from(text: &[]u8): TransformListParser;
    fn next(_: auto): !TransformListToken?;
    fn parseNext(_: auto): !TransformListToken;
}

export error TransformOriginError { MissingParameters, InvalidParameters, ZIndexIsPercentage }

export class TransformOrigin {
    x_offset: Length,
    y_offset: Length,
    z_offset: Length,
    fn new(x_offset: Length, y_offset: Length, z_offset: Length): TransformOrigin;
    fn fromStr(text: &[]u8): !TransformOrigin;
    fn eql(other: TransformOrigin): bool;
}

export class DropShadowValue {
    color: Color?,
    dx: Length,
    dy: Length,
    std_dev: Length,
}

export enum FilterValue {
    Blur,
    DropShadow,
    Brightness,
    Contrast,
    Grayscale,
    HueRotate,
    Invert,
    Opacity,
    Sepia,
    Saturate,
    Url
}

export error FilterValueListParserError { PercentageValue, NegativeValue, InvalidAngle, MissingDropShadowOffset, InvalidUrl }

export class FilterValueListParser {
    stream: Stream,
    fn from(text: &[]u8): FilterValueListParser;
    fn next(_: auto): !FilterValue?;
    fn parseNext(_: auto): !FilterValue;
}

export class PathMoveTo {
    abs: bool,
    x: f64,
    y: f64,
}

export class PathLineTo {
    abs: bool,
    x: f64,
    y: f64,
}

export class PathHLineTo {
    abs: bool,
    x: f64,
}

export class PathVLineTo {
    abs: bool,
    y: f64,
}

export class PathCurveTo {
    abs: bool,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x: f64,
    y: f64,
}

export class PathSmoothCurveTo {
    abs: bool,
    x2: f64,
    y2: f64,
    x: f64,
    y: f64,
}

export class PathQuadratic {
    abs: bool,
    x1: f64,
    y1: f64,
    x: f64,
    y: f64,
}

export class PathSmoothQuadratic {
    abs: bool,
    x: f64,
    y: f64,
}

export class PathEllipticalArc {
    abs: bool,
    rx: f64,
    ry: f64,
    x_axis_rotation: f64,
    large_arc: bool,
    sweep: bool,
    x: f64,
    y: f64,
}

export class PathClosePath {
    abs: bool,
}

export enum PathSegment {
    MoveTo,
    LineTo,
    HorizontalLineTo,
    VerticalLineTo,
    CurveTo,
    SmoothCurveTo,
    Quadratic,
    SmoothQuadratic,
    EllipticalArc,
    ClosePath
}

export class PathParser {
    stream: Stream,
    prev_cmd: u8?,
    fn from(text: &[]u8): PathParser;
    fn next(_: auto): !PathSegment?;
}

export class SimpleXY {
    x: f64,
    y: f64,
}

export class SimpleCurveTo {
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x: f64,
    y: f64,
}

export class SimpleQuadratic {
    x1: f64,
    y1: f64,
    x: f64,
    y: f64,
}

export enum SimplePathSegment {
    MoveTo,
    LineTo,
    CurveTo,
    Quadratic,
    ClosePath
}

export class SimplifyingPathParser {
    alloc: std.mem.Allocator,
    parser: PathParser,
    prev_mx: f64,
    prev_my: f64,
    prev_tx: f64,
    prev_ty: f64,
    prev_x: f64,
    prev_y: f64,
    prev_seg: PathSegment,
    prev_simple_seg: SimplePathSegment?,
    buffer: std.ArrayList(SimplePathSegment),
    fn from(alloc: std.mem.Allocator, text: &[]u8): SimplifyingPathParser;
    fn deinit(_: auto);
    fn next(_: auto): !SimplePathSegment?;
}

