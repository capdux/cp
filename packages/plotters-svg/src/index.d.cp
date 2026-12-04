// Type definitions for CP

export class SvgColor {
    r: u8,
    g: u8,
    b: u8,
    fn rgb(r: u8, g: u8, b: u8): SvgColor;
    fn black(): SvgColor;
    fn white(): SvgColor;
    fn red(): SvgColor;
    fn green(): SvgColor;
    fn blue(): SvgColor;
    fn toBackendColor(): BackendColor;
}

export fn psvgWriteByte(buf: []u8, pos: usize, b: u8): usize;
export fn psvgWriteStr(buf: []u8, pos: usize, s: string): usize;
export fn psvgWriteU32(buf: []u8, pos: usize, val: u32): usize;
export fn psvgWriteI32(buf: []u8, pos: usize, val: i32): usize;
export fn psvgWriteRgb(buf: []u8, pos: usize, c: SvgColor): usize;
export fn psvgWriteXmlEscaped(buf: []u8, pos: usize, text: string): usize;
export fn psvgEscapeXmlApos(buf: []u8, pos: usize, text: string): usize;
export fn psvgWriteHexByte(buf: []u8, pos: usize, val: u8): usize;
export fn makeSvgColor(buf: []u8, pos: usize, color: BackendColor): usize;
export fn psvgWriteF64(buf: []u8, pos: usize, val: f64): usize;
export fn makeSvgOpacity(buf: []u8, pos: usize, color: BackendColor): usize;
export class SvgCanvas {
    buf: []u8,
    pos: usize,
    overflowed: bool,
    fn new(buf: []u8): SvgCanvas;
    fn written(): usize;
    fn hasOverflow(): bool;
    fn slice(): string;
    fn begin(_: auto, width: u32, height: u32): bool;
    fn end(_: auto): usize;
    fn drawRect(_: auto, x: i32, y: i32, w: u32, h: u32, fill: SvgColor, stroke_width: u32): bool;
    fn drawLine(_: auto, x1: i32, y1: i32, x2: i32, y2: i32, stroke: SvgColor, stroke_width: u32): bool;
    fn drawCircle(_: auto, cx: i32, cy: i32, r: u32, fill: SvgColor): bool;
    fn drawPolyline(_: auto, xs: &[]i32, ys: &[]i32, stroke: SvgColor, stroke_width: u32): bool;
    fn drawText(_: auto, x: i32, y: i32, text: string, font_size: u32, fill: SvgColor): bool;
}

export class BackendColor {
    alpha: f64,
    rgb: [3]u8,
    fn rgba(r: u8, g: u8, b: u8, alpha: f64): BackendColor;
    fn fromRgb(r: u8, g: u8, b: u8): BackendColor;
    fn mix(value: f64): BackendColor;
    fn isTransparent(): bool;
    fn toSvgColor(): SvgColor;
    fn black(): BackendColor;
    fn white(): BackendColor;
    fn red(): BackendColor;
    fn green(): BackendColor;
    fn blue(): BackendColor;
    fn transparent(): BackendColor;
}

export class BackendCoord {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): BackendCoord;
    fn offset(dx: i32, dy: i32): BackendCoord;
}

export class BackendSize {
    width: u32,
    height: u32,
    fn new(width: u32, height: u32): BackendSize;
}

export enum HPos {
    Left,
    Right,
    Center
}

export fn hPosToSvgAnchor(h_pos: HPos): string;
export enum VPos {
    Top,
    Center,
    Bottom
}

export fn vPosToSvgDy(v_pos: VPos): string;
export class Pos {
    h_pos: HPos,
    v_pos: VPos,
    fn new(h_pos: HPos, v_pos: VPos): Pos;
}

export enum FontStyle {
    Normal,
    Oblique,
    Italic,
    Bold
}

export fn fontStyleAsStr(style: FontStyle): string;
export enum FontTransform {
    None,
    Rotate90,
    Rotate180,
    Rotate270
}

export fn fontTransformDegrees(trans: FontTransform): u32;
export enum DrawingErrorKind {
    DrawingError,
    FontError,
    BufferOverflow,
    InvalidBitmap
}

export fn drawingErrorMessage(err: DrawingErrorKind): string;
export class ShapeStyle {
    color: BackendColor,
    filled: bool,
    stroke_width: u32,
    fn new(color: BackendColor): ShapeStyle;
    fn withStrokeWidth(width: u32): ShapeStyle;
    fn asFilled(): ShapeStyle;
}

export class TextStyle {
    font_family: string,
    font_size: f64,
    font_style: FontStyle,
    color: BackendColor,
    pos: Pos,
    transform: FontTransform,
    fn new(font_family: string, font_size: f64): TextStyle;
    fn withColor(c: BackendColor): TextStyle;
    fn withPos(p: Pos): TextStyle;
    fn withFontStyle(fs: FontStyle): TextStyle;
    fn withTransform(t: FontTransform): TextStyle;
}

export trait BackendStyle {
    fn styleColor(): BackendColor;
    fn styleStrokeWidth(): u32;
}

export trait BackendTextStyle {
    fn textColor(): BackendColor;
    fn textSize(): f64;
    fn textAnchor(): Pos;
    fn textFamily(): string;
    fn textFontStyle(): FontStyle;
    fn textTransform(): FontTransform;
}

export trait DrawingBackend {
    fn getSize(): BackendSize;
    fn ensurePrepared(_: auto): DrawingErrorKind?;
    fn present(_: auto): DrawingErrorKind?;
    fn drawPixel(_: auto, point: BackendCoord, color: BackendColor): DrawingErrorKind?;
    fn drawLineStyled(_: auto, start: BackendCoord, end_pt: BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    fn drawRectStyled(_: auto, upper_left: BackendCoord, bottom_right: BackendCoord, style: ShapeStyle, fill: bool): DrawingErrorKind?;
    fn drawPath(_: auto, points: &[]BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    fn fillPolygon(_: auto, points: &[]BackendCoord, style: ShapeStyle): DrawingErrorKind?;
    fn drawCircleStyled(_: auto, center: BackendCoord, radius: u32, style: ShapeStyle, fill: bool): DrawingErrorKind?;
    fn drawTextStyled(_: auto, text: string, style: TextStyle, pos: BackendCoord): DrawingErrorKind?;
}

export trait DropBackend {
    fn dropBackend(_: auto);
}

export enum TargetKind {
    File,
    Buffer
}

export enum SvgTag {
    Svg,
    Circle,
    Line,
    Polygon,
    Polyline,
    Rectangle,
    Text,
    Image
}

export fn svgTagToName(tag: SvgTag): string;
export class SvgAttr {
    key: string,
    value: string,
}

export fn cvtBase64(val: u8): u8;
export fn encodeBase64ToBuf(dst: []u8, pos: usize, data: &[]u8): usize;
export fn encodePngDataUri(dst: []u8, pos: usize, png_bytes: &[]u8): usize;
export class SVGBackend {
    buf: []u8,
    pos: usize,
    overflowed: bool,
    target_kind: TargetKind,
    file_path: string,
    width: u32,
    height: u32,
    tag_stack: [SVG_TAG_STACK_CAP]SvgTag,
    tag_depth: usize,
    saved: bool,
    fn withString(buf: []u8, width: u32, height: u32): SVGBackend;
    fn newForFile(buf: []u8, path: string, width: u32, height: u32): SVGBackend;
    fn written(): usize;
    fn hasOverflow(): bool;
    fn isSaved(): bool;
    fn tagDepth(): usize;
    fn slice(): string;
    fn escapeAndPush(_: auto, value: string);
    fn openTag(_: auto, tag: SvgTag, attrs: &[]SvgAttr, close: bool): bool;
    fn closeTag(_: auto): bool;
    fn initSvgFile(_: auto);
    fn blitImageBase64(_: auto, pos: BackendCoord, img_w: u32, img_h: u32, png_bytes: &[]u8): DrawingErrorKind?;
}

export fn drawDebugTextBounds(backend: &mut SVGBackend, x0: i32, y0: i32, fx0: i32, fy0: i32, fx1: i32, fy1: i32, anchor: Pos): DrawingErrorKind?;
export fn blitBitmapPng(backend: &mut SVGBackend, pos: BackendCoord, img_w: u32, img_h: u32, png_bytes: &[]u8): DrawingErrorKind?;
