// Type definitions for CP

export fn contains(bit: u32, value: u32): bool;
export fn hasFlag(flags: u32, flag: u32): bool;
export fn setFlag(flags: u32, flag: u32): u32;
export fn clearFlag(flags: u32, flag: u32): u32;
export enum LogLevel {
    Debug,
    Info,
    Warn,
    Error
}

export class LogEntry {
    level: LogLevel,
    elapsed_ms: i64,
    message: &[]u8,
}

export class LoggerOptions {
    id: &[]u8,
    enabled: bool,
}

export class Logger {
    id: &[]u8,
    enabled: bool,
    start_ms: i64,
    tick: i64,
    entries: std.ArrayListUnmanaged(LogEntry),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, opts: LoggerOptions): Logger;
    fn deinit(_: auto);
    fn getTime(_: auto): i64;
    fn record(_: auto, level: LogLevel, msg: &[]u8);
    fn debug(_: auto, msg: &[]u8);
    fn info(_: auto, msg: &[]u8);
    fn warn(_: auto, msg: &[]u8);
    fn errorLog(_: auto, msg: &[]u8);
    fn entryCount(): usize;
    fn clear(_: auto);
}

export class Features {
    support_range_bounds: bool,
    support_svg_drawing: bool,
    support_foreign_object_drawing: bool,
    support_crossorigin_images: bool,
    support_response_type: bool,
    support_svg_images: bool,
    support_image_rendering: bool,
    support_webkit_line_clamp: bool,
    support_box_shadow: bool,
    support_linear_gradient: bool,
    support_radial_gradient: bool,
    fn defaultFeatures(): Features;
    fn supportsForeignObject(): bool;
    fn supportsCors(): bool;
}

export fn createForeignObjectSvgHeader(width: f64, height: f64, alloc: std.mem.Allocator): ![]u8;
export class ResourceOptions {
    allow_taint: bool,
    image_timeout: u32,
    proxy: (&[]u8)?,
    use_cors: bool,
}

export enum CacheEntryKind {
    Image,
    Svg,
    Raw
}

export class CachedImage {
    width: u32,
    height: u32,
    pixels: []u8,
    kind: CacheEntryKind,
}

export class CacheItem {
    key: &[]u8,
    image: CachedImage,
}

export class Cache {
    options: ResourceOptions,
    origin: &[]u8,
    items: std.ArrayListUnmanaged(CacheItem),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, options: ResourceOptions, origin: &[]u8): Cache;
    fn deinit(_: auto);
    fn has(key: &[]u8): bool;
    fn match(key: &[]u8): CachedImage?;
    fn put(_: auto, key: &[]u8, width: u32, height: u32, pixels: &[]u8, kind: CacheEntryKind): !void;
    fn addImage(_: auto, src: &[]u8): !bool;
    fn hasProxy(): bool;
    fn isSameOrigin(url: &[]u8): bool;
    fn buildProxyUrl(src: &[]u8, alloc: std.mem.Allocator): ![]u8;
    fn count(): usize;
}

export fn isInlineImage(src: &[]u8): bool;
export fn isInlineBase64Image(src: &[]u8): bool;
export fn isBlobImage(src: &[]u8): bool;
export fn isSvg(src: &[]u8): bool;
export fn extractOrigin(url: &[]u8): &[]u8;
export class ContextOptions {
    logging: bool,
    allow_taint: bool,
    image_timeout: u32,
    proxy: (&[]u8)?,
    use_cors: bool,
    origin: &[]u8,
}

export class Context {
    instance_id: u32,
    window_bounds: Bounds,
    logger: Logger,
    cache: Cache,
    features: Features,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, options: ContextOptions, window_bounds: Bounds, instance_id: u32): Context;
    fn deinit(_: auto);
}

export enum TokenType {
    StringToken,
    BadStringToken,
    LeftParenthesisToken,
    RightParenthesisToken,
    CommaToken,
    HashToken,
    DelimToken,
    AtKeywordToken,
    PrefixMatchToken,
    DashMatchToken,
    IncludeMatchToken,
    LeftCurlyBracketToken,
    RightCurlyBracketToken,
    SuffixMatchToken,
    SubstringMatchToken,
    DimensionToken,
    PercentageToken,
    NumberToken,
    Function,
    FunctionToken,
    IdentToken,
    ColumnToken,
    UrlToken,
    BadUrlToken,
    CDCToken,
    CDOToken,
    ColonToken,
    SemicolonToken,
    LeftSquareBracketToken,
    RightSquareBracketToken,
    UnicodeRangeToken,
    WhitespaceToken,
    EofToken
}

export class Token {
    kind: TokenType,
    value: &[]u8,
    number: f64,
    unit: &[]u8,
    flags: u32,
    start: u32,
    end: u32,
    owned_value: bool,
    owned_unit: bool,
    fn simple(kind: TokenType): Token;
    fn eof(): Token;
    fn delim(ch: &[]u8): Token;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Token;
}

export fn isDigit(c: u32): bool;
export fn isHex(c: u32): bool;
export fn isLetter(c: u32): bool;
export fn isWhiteSpace(c: u32): bool;
export fn isIdentifierStart(c1: u32, c2: u32, c3: u32): bool;
export fn isNumberStart(c1: u32, c2: u32, c3: u32): bool;
export fn appendCodePointUtf8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u32): !void;
export fn decodeUtf8ToCodePoints(alloc: std.mem.Allocator, input: &[]u8): !std.ArrayListUnmanaged(u32);
export fn asciiEqualsIgnoreCase(a: &[]u8, b: &[]u8): bool;
export class Tokenizer {
    input: std.ArrayListUnmanaged(u32),
    pos: usize,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): Tokenizer;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !void;
    fn read(_: auto): !std.ArrayListUnmanaged(Token);
    fn peek(offset: usize): u32;
    fn consumeCodePoint(_: auto): u32;
    fn reconsume(_: auto);
    fn consumeComments(_: auto);
    fn consumeToken(_: auto): !Token;
    fn makeDelimToken(_: auto, c: u32): !Token;
    fn consumeEscapedCodePoint(_: auto): u32;
    fn consumeName(_: auto): ![]u8;
    fn consumeNumber(_: auto): !struct { value: f64, flags: u32 };
    fn consumeNumericToken(_: auto): !Token;
    fn consumeStringToken(_: auto, ending: u32): !Token;
    fn consumeIdentLikeToken(_: auto): !Token;
    fn consumeUrlToken(_: auto): !Token;
    fn consumeBadUrlRemnants(_: auto);
    fn consumeUnicodeRangeToken(_: auto): Token;
}

export enum CSSValueKind {
    Token,
    Function,
    SimpleBlock
}

export class CSSValue {
    kind: CSSValueKind,
    token: Token,
    name: &[]u8,
    owned_name: bool,
    block_type: TokenType,
    values: std.ArrayListUnmanaged(CSSValue),
    fn fromToken(tok: Token): CSSValue;
    fn eof(): CSSValue;
    fn tokenType(): TokenType;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CSSValue;
}

export class Parser {
    tokens: std.ArrayListUnmanaged(Token),
    pos: usize,
    alloc: std.mem.Allocator,
    fn create(alloc: std.mem.Allocator, value: &[]u8): !Parser;
    fn deinit(_: auto);
    fn parseValue(alloc: std.mem.Allocator, value: &[]u8): !CSSValue;
    fn parseValues(alloc: std.mem.Allocator, value: &[]u8): !std.ArrayListUnmanaged(CSSValue);
    fn parseComponentValue(_: auto): !CSSValue;
    fn parseComponentValues(_: auto): !std.ArrayListUnmanaged(CSSValue);
    fn consumeComponentValue(_: auto): !CSSValue;
    fn consumeSimpleBlock(_: auto, block_type: TokenType): !CSSValue;
    fn consumeFunction(_: auto, fn_tok: Token): !CSSValue;
    fn consumeToken(_: auto): Token;
    fn reconsumeToken(_: auto, tok: Token);
}

export fn freeCSSValueList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(CSSValue));
export fn isDimensionToken(val: CSSValue): bool;
export fn isNumberToken(val: CSSValue): bool;
export fn isPercentageToken(val: CSSValue): bool;
export fn isIdentToken(val: CSSValue): bool;
export fn isStringToken(val: CSSValue): bool;
export fn isUrlToken(val: CSSValue): bool;
export fn isHashToken(val: CSSValue): bool;
export fn isFunctionValue(val: CSSValue): bool;
export fn isIdentWithValue(val: CSSValue, expected: &[]u8): bool;
export fn nonWhiteSpace(val: CSSValue): bool;
export fn nonFunctionArgSeparator(val: CSSValue): bool;
export class FunctionArgSlice {
    items: std.ArrayListUnmanaged(CSSValue),
}

export fn parseFunctionArgs(alloc: std.mem.Allocator, values: &[]CSSValue): !std.ArrayListUnmanaged(FunctionArgSlice);
export fn freeFunctionArgs(alloc: std.mem.Allocator, args: &mut std.ArrayListUnmanaged(FunctionArgSlice));
export fn deg(value: f64): f64;
export fn grad(value: f64): f64;
export fn rad(value: f64): f64;
export fn turn(value: f64): f64;
export fn isAngle(val: CSSValue): bool;
export fn parseAngle(val: CSSValue): f64;
export fn parseNamedSide(tokens: &[]CSSValue): f64?;
export fn parseAngleOrNamedSide(tokens: &[]CSSValue): f64?;
export enum LengthUnit {
    Px,
    Percent,
    Em,
    Rem,
    Pt,
    Pc,
    In,
    Cm,
    Mm,
    Vw,
    Vh,
    Unitless
}

export class LengthPercentage {
    number: f64,
    unit: LengthUnit,
    fn px(n: f64): LengthPercentage;
    fn percent(n: f64): LengthPercentage;
    fn zero(): LengthPercentage;
    fn isPercentage(): bool;
    fn isZero(): bool;
}

export class LengthPercentageTuple {
    first: LengthPercentage,
    second: LengthPercentage,
}

export fn isLength(val: CSSValue): bool;
export fn isLengthPercentage(val: CSSValue): bool;
export fn isDimensionPercentage(val: CSSValue): bool;
export fn parseLengthUnit(unit: &[]u8): LengthUnit;
export fn parseLengthPercentage(val: CSSValue): LengthPercentage;
export fn getAbsoluteValue(token: LengthPercentage, parent: f64): f64;
export fn getAbsoluteValueForTuple(tuple: LengthPercentageTuple, width: f64, height: f64): [2]f64;
export fn parseLengthPercentageTuple(tokens: &[]CSSValue): LengthPercentageTuple;
export fn parseTime(val: CSSValue): f64;
export fn isTime(val: CSSValue): bool;
export class NamedColorEntry {
    name: &[]u8,
    value: u32,
}

export fn lookupNamedColor(name: &[]u8): u32?;
export fn pack(r: f64, g: f64, b: f64, a: f64): Color;
export fn packBytes(r: u8, g: u8, b: u8, a: u8): Color;
export class Rgba {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
}

export fn unpack(color: Color): Rgba;
export fn isTransparent(color: Color): bool;
export fn asString(alloc: std.mem.Allocator, color: Color): ![]u8;
export fn parseHexColor(hex: &[]u8): Color?;
export fn parseRgbArgs(args: &[]CSSValue): Color;
export fn hue2rgb(t1: f64, t2: f64, hue_in: f64): f64;
export fn parseHslArgs(args: &[]CSSValue): Color;
export fn parseColorValue(val: CSSValue): Color;
export fn parseColor(alloc: std.mem.Allocator, value: &[]u8): !Color;
export fn isColorValue(val: CSSValue): bool;
export enum ListStyleType {
    None,
    Disc,
    Circle,
    Square,
    Decimal,
    CjkDecimal,
    DecimalLeadingZero,
    LowerRoman,
    UpperRoman,
    LowerGreek,
    LowerAlpha,
    UpperAlpha,
    ArabicIndic,
    Armenian,
    Bengali,
    Cambodian,
    CjkEarthlyBranch,
    CjkHeavenlyStem,
    CjkIdeographic,
    Devanagari,
    EthiopicNumeric,
    Georgian,
    Gujarati,
    Gurmukhi,
    Hebrew,
    Hiragana,
    HiraganaIroha,
    JapaneseFormal,
    JapaneseInformal,
    Kannada,
    Katakana,
    KatakanaIroha,
    Khmer,
    KoreanHangulFormal,
    KoreanHanjaFormal,
    KoreanHanjaInformal,
    Lao,
    LowerArmenian,
    Malayalam,
    Mongolian,
    Myanmar,
    Oriya,
    Persian,
    SimpChineseFormal,
    SimpChineseInformal,
    Tamil,
    Telugu,
    Thai,
    Tibetan,
    TradChineseFormal,
    TradChineseInformal,
    UpperArmenian,
    DisclosureOpen,
    DisclosureClosed
}

export fn createCounterText(alloc: std.mem.Allocator, value: i32, style: ListStyleType, append_suffix: bool): ![]u8;
export class CounterEntry {
    name: &[]u8,
    values: std.ArrayListUnmanaged(i32),
}

export class CounterState {
    entries: std.ArrayListUnmanaged(CounterEntry),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): CounterState;
    fn deinit(_: auto);
    fn findIndex(name: &[]u8): usize?;
    fn reset(_: auto, name: &[]u8, value: i32): !void;
    fn increment(_: auto, name: &[]u8, delta: i32): !void;
    fn pop(_: auto, name: &[]u8);
    fn getCounterValue(name: &[]u8): i32;
    fn formatCounter(alloc: std.mem.Allocator, name: &[]u8, style: ListStyleType): ![]u8;
    fn formatCounters(alloc: std.mem.Allocator, name: &[]u8, separator: &[]u8, style: ListStyleType): ![]u8;
}

export enum CSSImageType {
    None,
    Url,
    LinearGradient,
    RadialGradient
}

export enum RadialGradientShape {
    Circle,
    Ellipse
}

export enum RadialGradientExtent {
    ClosestSide,
    ClosestCorner,
    FarthestSide,
    FarthestCorner
}

export class UnprocessedColorStop {
    color: Color,
    stop: LengthPercentage?,
}

export class ColorStop {
    color: Color,
    stop: f64,
}

export class CSSImageValue {
    kind: CSSImageType,
    url: &[]u8,
    owned_url: bool,
    angle: f64,
    shape: RadialGradientShape,
    extent: RadialGradientExtent,
    position_x: LengthPercentage,
    position_y: LengthPercentage,
    has_explicit_size: bool,
    size_x: LengthPercentage,
    size_y: LengthPercentage,
    repeating: bool,
    stops: std.ArrayListUnmanaged(UnprocessedColorStop),
    fn none(): CSSImageValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CSSImageValue;
}

export fn parseColorStop(tokens: &[]CSSValue): UnprocessedColorStop?;
export fn parseLinearGradient(alloc: std.mem.Allocator, values: &[]CSSValue, repeating: bool): !CSSImageValue;
export fn parsePrefixLinearGradient(alloc: std.mem.Allocator, values: &[]CSSValue, repeating: bool): !CSSImageValue;
export fn parseRadialGradient(alloc: std.mem.Allocator, values: &[]CSSValue, repeating: bool): !CSSImageValue;
export fn parseWebkitGradient(alloc: std.mem.Allocator, values: &[]CSSValue): !CSSImageValue;
export fn parseImage(alloc: std.mem.Allocator, val: CSSValue): !CSSImageValue;
export fn processColorStops(alloc: std.mem.Allocator, stops: &[]UnprocessedColorStop, line_length: f64): !std.ArrayListUnmanaged(ColorStop);
export class GradientLine {
    line_length: f64,
    x0: f64,
    x1: f64,
    y0: f64,
    y1: f64,
}

export fn calculateGradientDirection(angle: f64, width: f64, height: f64): GradientLine;
export class RadialGeometry {
    cx: f64,
    cy: f64,
    rx: f64,
    ry: f64,
}

export fn calculateRadius(img: CSSImageValue, width: f64, height: f64): RadialGeometry;
export enum BackgroundClip {
    BorderBox,
    PaddingBox,
    ContentBox
}

export fn parseBackgroundClip(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(BackgroundClip);
export enum BackgroundOrigin {
    BorderBox,
    PaddingBox,
    ContentBox
}

export fn parseBackgroundOrigin(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(BackgroundOrigin);
export enum BackgroundRepeat {
    Repeat,
    NoRepeat,
    RepeatX,
    RepeatY
}

export fn parseBackgroundRepeat(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(BackgroundRepeat);
export fn parseBackgroundPosition(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(LengthPercentageTuple);
export enum BackgroundSizeKind {
    Auto,
    Contain,
    Cover,
    Length
}

export class BackgroundSizeInfo {
    kind: BackgroundSizeKind,
    width: LengthPercentage,
    height: LengthPercentage,
    has_height: bool,
}

export fn parseBackgroundSize(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(BackgroundSizeInfo);
export fn parseBackgroundImage(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(CSSImageValue);
export enum BorderStyle {
    None,
    Solid,
    Dashed,
    Dotted,
    Double,
    Groove,
    Ridge,
    Inset,
    Outset
}

export fn parseBorderStyle(val: CSSValue): BorderStyle;
export fn parseBorderWidth(val: CSSValue): f64;
export class BoxShadowItem {
    inset: bool,
    color: Color,
    offset_x: LengthPercentage,
    offset_y: LengthPercentage,
    blur: LengthPercentage,
    spread: LengthPercentage,
}

export fn parseBoxShadow(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(BoxShadowItem);
export enum Direction {
    Ltr,
    Rtl
}

export fn parseDirection(val: CSSValue): Direction;
export fn parseDisplayValue(name: &[]u8): u32;
export fn parseDisplay(tokens: &[]CSSValue): u32;
export enum Float {
    None,
    Left,
    Right,
    InlineStart,
    InlineEnd
}

export fn parseFloat(val: CSSValue): Float;
export enum FontStyle {
    Normal,
    Italic,
    Oblique
}

export fn parseFontStyle(val: CSSValue): FontStyle;
export fn parseFontWeight(val: CSSValue): u32;
export fn parseFontFamily(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged([]const u8);
export fn parseLetterSpacing(val: CSSValue): f64;
export enum LineBreak {
    Normal,
    Strict
}

export fn parseLineBreak(val: CSSValue): LineBreak;
export fn parseLineHeight(val: CSSValue, font_size: f64): f64;
export enum ListStylePosition {
    Inside,
    Outside
}

export fn parseListStylePosition(val: CSSValue): ListStylePosition;
export fn parseListStyleType(val: CSSValue): ListStyleType;
export fn parseOpacity(val: CSSValue): f64;
export enum Overflow {
    Visible,
    Hidden,
    Scroll,
    Clip,
    Auto
}

export fn parseOverflow(tokens: &[]CSSValue): [2]Overflow;
export enum OverflowWrap {
    Normal,
    BreakWord
}

export fn parseOverflowWrap(val: CSSValue): OverflowWrap;
export enum PaintOrderLayer {
    Fill,
    Stroke,
    Markers
}

export fn parsePaintOrder(tokens: &[]CSSValue): [3]PaintOrderLayer;
export enum Position {
    Static,
    Relative,
    Absolute,
    Fixed,
    Sticky
}

export fn parsePosition(val: CSSValue): Position;
export class QuotePair {
    open: &[]u8,
    close: &[]u8,
}

export fn getQuote(pairs: &[]QuotePair, depth: usize, open: bool): &[]u8;
export enum TextAlign {
    Left,
    Center,
    Right,
    Justify
}

export fn parseTextAlign(val: CSSValue): TextAlign;
export fn parseTextDecorationLine(tokens: &[]CSSValue): u32;
export class TextShadowItem {
    color: Color,
    offset_x: LengthPercentage,
    offset_y: LengthPercentage,
    blur: LengthPercentage,
}

export fn parseTextShadow(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(TextShadowItem);
export enum TextTransform {
    None,
    Uppercase,
    Lowercase,
    Capitalize
}

export fn parseTextTransform(val: CSSValue): TextTransform;
export class TransformMatrix {
    m: [6]f64,
    fn identity(): TransformMatrix;
    fn isIdentity(): bool;
    fn applyPoint(x: f64, y: f64): [2]f64;
    fn multiply(other: TransformMatrix): TransformMatrix;
}

export fn parseTransform(val: CSSValue): TransformMatrix?;
export fn parseTransformOrigin(tokens: &[]CSSValue): LengthPercentageTuple;
export enum Visibility {
    Visible,
    Hidden,
    Collapse
}

export fn parseVisibility(val: CSSValue): Visibility;
export enum WordBreak {
    Normal,
    BreakAll,
    KeepAll
}

export fn parseWordBreak(val: CSSValue): WordBreak;
export class ZIndex {
    order: i32,
    auto: bool,
}

export fn parseZIndex(val: CSSValue): ZIndex;
export fn parseDuration(alloc: std.mem.Allocator, tokens: &[]CSSValue): !std.ArrayListUnmanaged(f64);
export class CounterItem {
    counter: &[]u8,
    value: i32,
}

export fn parseCounterSpec(alloc: std.mem.Allocator, tokens: &[]CSSValue, default_val: i32): !std.ArrayListUnmanaged(CounterItem);
export fn parseWebkitTextStrokeWidth(val: CSSValue): f64;
export class RawCSSDeclaration {
    animation_duration: &[]u8,
    background_clip: &[]u8,
    background_color: &[]u8,
    background_image: &[]u8,
    background_origin: &[]u8,
    background_position: &[]u8,
    background_repeat: &[]u8,
    background_size: &[]u8,
    border_top_color: &[]u8,
    border_right_color: &[]u8,
    border_bottom_color: &[]u8,
    border_left_color: &[]u8,
    border_top_left_radius: &[]u8,
    border_top_right_radius: &[]u8,
    border_bottom_right_radius: &[]u8,
    border_bottom_left_radius: &[]u8,
    border_top_style: &[]u8,
    border_right_style: &[]u8,
    border_bottom_style: &[]u8,
    border_left_style: &[]u8,
    border_top_width: &[]u8,
    border_right_width: &[]u8,
    border_bottom_width: &[]u8,
    border_left_width: &[]u8,
    box_shadow: &[]u8,
    color: &[]u8,
    direction: &[]u8,
    display: &[]u8,
    css_float: &[]u8,
    font_family: &[]u8,
    font_size: &[]u8,
    font_style: &[]u8,
    font_variant: &[]u8,
    font_weight: &[]u8,
    letter_spacing: &[]u8,
    line_break: &[]u8,
    line_height: &[]u8,
    list_style_image: &[]u8,
    list_style_position: &[]u8,
    list_style_type: &[]u8,
    margin_top: &[]u8,
    margin_right: &[]u8,
    margin_bottom: &[]u8,
    margin_left: &[]u8,
    opacity: &[]u8,
    overflow: &[]u8,
    overflow_wrap: &[]u8,
    padding_top: &[]u8,
    padding_right: &[]u8,
    padding_bottom: &[]u8,
    padding_left: &[]u8,
    paint_order: &[]u8,
    position: &[]u8,
    text_align: &[]u8,
    text_decoration_color: (&[]u8)?,
    text_decoration_line: &[]u8,
    text_shadow: &[]u8,
    text_transform: &[]u8,
    transform: &[]u8,
    transform_origin: &[]u8,
    visibility: &[]u8,
    webkit_text_stroke_color: &[]u8,
    webkit_text_stroke_width: &[]u8,
    word_break: &[]u8,
    z_index: &[]u8,
    content: &[]u8,
    counter_increment: &[]u8,
    counter_reset: &[]u8,
}

export class CSSParsedDeclaration {
    animation_duration: std.ArrayListUnmanaged(f64),
    background_clip: std.ArrayListUnmanaged(BackgroundClip),
    background_color: Color,
    background_image: std.ArrayListUnmanaged(CSSImageValue),
    background_origin: std.ArrayListUnmanaged(BackgroundOrigin),
    background_position: std.ArrayListUnmanaged(LengthPercentageTuple),
    background_repeat: std.ArrayListUnmanaged(BackgroundRepeat),
    background_size: std.ArrayListUnmanaged(BackgroundSizeInfo),
    border_top_color: Color,
    border_right_color: Color,
    border_bottom_color: Color,
    border_left_color: Color,
    border_top_left_radius: LengthPercentageTuple,
    border_top_right_radius: LengthPercentageTuple,
    border_bottom_right_radius: LengthPercentageTuple,
    border_bottom_left_radius: LengthPercentageTuple,
    border_top_style: BorderStyle,
    border_right_style: BorderStyle,
    border_bottom_style: BorderStyle,
    border_left_style: BorderStyle,
    border_top_width: f64,
    border_right_width: f64,
    border_bottom_width: f64,
    border_left_width: f64,
    box_shadow: std.ArrayListUnmanaged(BoxShadowItem),
    color: Color,
    direction: Direction,
    display: u32,
    float: Float,
    font_family: std.ArrayListUnmanaged([]const u8),
    font_size: LengthPercentage,
    font_style: FontStyle,
    font_weight: u32,
    letter_spacing: f64,
    line_break: LineBreak,
    line_height: f64,
    list_style_position: ListStylePosition,
    list_style_type: ListStyleType,
    margin_top: LengthPercentage,
    margin_right: LengthPercentage,
    margin_bottom: LengthPercentage,
    margin_left: LengthPercentage,
    opacity: f64,
    overflow_x: Overflow,
    overflow_y: Overflow,
    overflow_wrap: OverflowWrap,
    padding_top: LengthPercentage,
    padding_right: LengthPercentage,
    padding_bottom: LengthPercentage,
    padding_left: LengthPercentage,
    paint_order: [3]PaintOrderLayer,
    position: Position,
    text_align: TextAlign,
    text_decoration_color: Color,
    text_decoration_line: u32,
    text_shadow: std.ArrayListUnmanaged(TextShadowItem),
    text_transform: TextTransform,
    transform: TransformMatrix?,
    transform_origin: LengthPercentageTuple,
    visibility: Visibility,
    webkit_text_stroke_color: Color,
    webkit_text_stroke_width: f64,
    word_break: WordBreak,
    z_index: ZIndex,
    alloc: std.mem.Allocator,
    fn parse(alloc: std.mem.Allocator, decl: RawCSSDeclaration): !CSSParsedDeclaration;
    fn deinit(_: auto);
    fn isVisible(): bool;
    fn isTransparent(): bool;
    fn isTransformed(): bool;
    fn isPositioned(): bool;
    fn isPositionedWithZIndex(): bool;
    fn isFloating(): bool;
    fn isInlineLevel(): bool;
}

export class CSSParsedCounterDeclaration {
    counter_increment: std.ArrayListUnmanaged(CounterItem),
    counter_reset: std.ArrayListUnmanaged(CounterItem),
    alloc: std.mem.Allocator,
    fn parse(alloc: std.mem.Allocator, inc_str: &[]u8, reset_str: &[]u8): !CSSParsedCounterDeclaration;
    fn deinit(_: auto);
}

export class Bounds {
    left: f64,
    top: f64,
    width: f64,
    height: f64,
    fn init(x: f64, y: f64, w: f64, h: f64): Bounds;
    fn empty(): Bounds;
    fn add(x: f64, y: f64, w: f64, h: f64): Bounds;
    fn right(): f64;
    fn bottom(): f64;
    fn isEmpty(): bool;
    fn containsPoint(x: f64, y: f64): bool;
    fn intersect(other: Bounds): Bounds;
    fn unionBounds(other: Bounds): Bounds;
    fn fromClientRect(client_left: f64, client_top: f64, client_width: f64, client_height: f64, scroll_x: f64, scroll_y: f64): Bounds;
}

export fn parseDocumentSize(body_scroll_w: f64, doc_scroll_w: f64, body_offset_w: f64, doc_offset_w: f64, body_scroll_h: f64, doc_scroll_h: f64, body_offset_h: f64, doc_offset_h: f64): Bounds;
export class TextBounds {
    text: &[]u8,
    bounds: Bounds,
    owned: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn applyTextTransform(alloc: std.mem.Allocator, text: &[]u8, transform: TextTransform): ![]u8;
export fn segmentGraphemes(alloc: std.mem.Allocator, text: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn breakText(alloc: std.mem.Allocator, text: &[]u8, word_break: WordBreak, overflow_wrap: OverflowWrap, letter_spacing: f64): !std.ArrayListUnmanaged([]const u8);
export fn layoutTextBounds(alloc: std.mem.Allocator, raw_text: &[]u8, container_bounds: Bounds, font_size: f64, line_height: f64, letter_spacing: f64, transform: TextTransform, word_break: WordBreak, overflow_wrap: OverflowWrap): !std.ArrayListUnmanaged(TextBounds);
export enum DomNodeKind {
    Element,
    Text,
    Comment
}

export class DomAttr {
    name: &[]u8,
    value: &[]u8,
}

export class DomNode {
    id: u32,
    kind: DomNodeKind,
    tag: &[]u8,
    text: &[]u8,
    parent: u32,
    children: std.ArrayListUnmanaged(u32),
    attrs: std.ArrayListUnmanaged(DomAttr),
    styles: RawCSSDeclaration,
    bounds: Bounds,
    input_type: &[]u8,
    input_value: &[]u8,
    checked: bool,
    ol_start: i32,
    ol_reversed: bool,
    li_value: i32?,
    img_src: &[]u8,
    intrinsic_width: u32,
    intrinsic_height: u32,
    canvas_pixels: &[]u8,
    svg_markup: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getAttribute(name: &[]u8): (&[]u8)?;
    fn hasAttribute(name: &[]u8): bool;
    fn isTag(tag_name: &[]u8): bool;
}

export class DomWindow {
    inner_width: f64,
    inner_height: f64,
    page_x_offset: f64,
    page_y_offset: f64,
    device_pixel_ratio: f64,
}

export class DomDocument {
    nodes: std.ArrayListUnmanaged(DomNode),
    document_element: u32,
    body: u32,
    window: DomWindow,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): DomDocument;
    fn deinit(_: auto);
    fn createElement(_: auto, tag: &[]u8, bounds: Bounds, styles: RawCSSDeclaration): !u32;
    fn createTextNode(_: auto, text: &[]u8, bounds: Bounds): !u32;
    fn appendChild(_: auto, parent_id: u32, child_id: u32): !void;
    fn setAttribute(_: auto, node_id: u32, name: &[]u8, value: &[]u8): !void;
    fn setInputState(_: auto, node_id: u32, input_type: &[]u8, value: &[]u8, checked: bool): !void;
    fn setImageSource(_: auto, node_id: u32, src: &[]u8, width: u32, height: u32): !void;
    fn setCanvasPixels(_: auto, node_id: u32, width: u32, height: u32, pixels: &[]u8): !void;
    fn setSvgMarkup(_: auto, node_id: u32, markup: &[]u8, width: u32, height: u32): !void;
    fn getNode(node_id: u32): DomNode?;
    fn nodeCount(): usize;
}

export enum ElementKind {
    Generic,
    LI,
    OL,
    Select,
    Textarea,
    Canvas,
    Image,
    IFrame,
    Input,
    SVG
}

export class TextContainer {
    text: &[]u8,
    text_bounds: std.ArrayListUnmanaged(TextBounds),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ElementContainer {
    id: u32,
    dom_id: u32,
    kind: ElementKind,
    tag: &[]u8,
    styles: CSSParsedDeclaration,
    bounds: Bounds,
    flags: u32,
    text_nodes: std.ArrayListUnmanaged(TextContainer),
    children: std.ArrayListUnmanaged(u32),
    li_value: i32,
    has_li_value: bool,
    ol_start: i32,
    ol_reversed: bool,
    form_value: &[]u8,
    input_type: &[]u8,
    input_checked: bool,
    img_src: &[]u8,
    intrinsic_width: u32,
    intrinsic_height: u32,
    canvas_pixels: &[]u8,
    svg_markup: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerTree {
    containers: std.ArrayListUnmanaged(ElementContainer),
    root_id: u32,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): ContainerTree;
    fn deinit(_: auto);
    fn count(): usize;
}

export fn classifyElementKind(tag: &[]u8): ElementKind;
export fn isListOwnerTag(tag: &[]u8): bool;
export fn isReplacedElementKind(kind: ElementKind): bool;
export fn parseTree(alloc: std.mem.Allocator, ctx: &mut Context, doc: &DomDocument, root_dom_id: u32): !ContainerTree;
export class CloneOptions {
    allow_taint: bool,
    inline_images: bool,
    copy_styles: bool,
    ignore_tag: (&[]u8)?,
}

export class ClonedIFrame {
    bounds: Bounds,
    attached: bool,
}

export class DocumentCloner {
    cloned_doc: DomDocument,
    cloned_reference_id: u32,
    counters: CounterState,
    options: CloneOptions,
    cloned_count: usize,
    ignored_count: usize,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, ctx: &mut Context, src_doc: &DomDocument, reference_id: u32, options: CloneOptions): !DocumentCloner;
    fn deinit(_: auto);
    fn shouldIgnore(node: DomNode): bool;
    fn cloneNode(_: auto, ctx: &mut Context, src_doc: &DomDocument, src_id: u32, reference_id: u32): !u32;
    fn toIFrame(window_bounds: Bounds): ClonedIFrame;
    fn destroy(iframe: &mut ClonedIFrame): bool;
}

export class Vector {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Vector;
    fn add(delta_x: f64, delta_y: f64): Vector;
    fn lerp(other: Vector, t: f64): Vector;
    fn eql(other: Vector): bool;
}

export class BezierCurve {
    start: Vector,
    start_control: Vector,
    end_control: Vector,
    end: Vector,
    fn init(start: Vector, start_control: Vector, end_control: Vector, end: Vector): BezierCurve;
    fn subdivide(t: f64, first_half: bool): BezierCurve;
    fn add(delta_x: f64, delta_y: f64): BezierCurve;
    fn reverse(): BezierCurve;
    fn eval(t: f64): Vector;
    fn eql(other: BezierCurve): bool;
}

export enum PathType {
    Vector,
    BezierCurve
}

export class PathSegment {
    kind: PathType,
    vec: Vector,
    curve: BezierCurve,
    fn fromVector(v: Vector): PathSegment;
    fn fromCurve(c: BezierCurve): PathSegment;
    fn add(dx: f64, dy: f64): PathSegment;
    fn reverse(): PathSegment;
    fn eql(other: PathSegment): bool;
}

export class QuadPath {
    segments: [4]PathSegment,
}

export fn equalQuadPath(a: QuadPath, b: QuadPath): bool;
export fn transformPath(alloc: std.mem.Allocator, path: &[]PathSegment, delta_x: f64, delta_y: f64, delta_w: f64, delta_h: f64): !std.ArrayListUnmanaged(PathSegment);
export fn calculateBorderBox(bounds: Bounds): Bounds;
export fn calculatePaddingBox(bounds: Bounds, styles: &CSSParsedDeclaration): Bounds;
export fn calculateContentBox(bounds: Bounds, styles: &CSSParsedDeclaration): Bounds;
export enum Corner {
    TopLeft,
    TopRight,
    BottomRight,
    BottomLeft
}

export fn getCurvePoints(x: f64, y: f64, r1: f64, r2: f64, position: Corner): PathSegment;
export class BoundCurves {
    top_left_border_double_outer_box: PathSegment,
    top_right_border_double_outer_box: PathSegment,
    bottom_right_border_double_outer_box: PathSegment,
    bottom_left_border_double_outer_box: PathSegment,
    top_left_border_double_inner_box: PathSegment,
    top_right_border_double_inner_box: PathSegment,
    bottom_right_border_double_inner_box: PathSegment,
    bottom_left_border_double_inner_box: PathSegment,
    top_left_border_stroke: PathSegment,
    top_right_border_stroke: PathSegment,
    bottom_right_border_stroke: PathSegment,
    bottom_left_border_stroke: PathSegment,
    top_left_border_box: PathSegment,
    top_right_border_box: PathSegment,
    bottom_right_border_box: PathSegment,
    bottom_left_border_box: PathSegment,
    top_left_padding_box: PathSegment,
    top_right_padding_box: PathSegment,
    bottom_right_padding_box: PathSegment,
    bottom_left_padding_box: PathSegment,
    top_left_content_box: PathSegment,
    top_right_content_box: PathSegment,
    bottom_right_content_box: PathSegment,
    bottom_left_content_box: PathSegment,
    fn init(bounds: Bounds, styles: &CSSParsedDeclaration): BoundCurves;
}

export fn calculateBorderBoxPath(curves: BoundCurves): QuadPath;
export fn calculatePaddingBoxPath(curves: BoundCurves): QuadPath;
export fn calculateContentBoxPath(curves: BoundCurves): QuadPath;
export enum EffectType {
    Transform,
    Clip,
    Opacity
}

export class RenderEffect {
    kind: EffectType,
    target: u32,
    offset_x: f64,
    offset_y: f64,
    matrix: TransformMatrix,
    clip_path: QuadPath?,
    opacity: f64,
    fn transform(offset_x: f64, offset_y: f64, matrix: TransformMatrix): RenderEffect;
    fn clip(path: QuadPath, target: u32): RenderEffect;
    fn makeOpacity(alpha: f64): RenderEffect;
}

export fn isTransformEffect(e: RenderEffect): bool;
export fn isClipEffect(e: RenderEffect): bool;
export fn isOpacityEffect(e: RenderEffect): bool;
export fn calculateBackgroundPositioningArea(origin: BackgroundOrigin, bounds: Bounds, styles: &CSSParsedDeclaration): Bounds;
export fn calculateBackgroundPaintingArea(curves: BoundCurves, clip: BackgroundClip): QuadPath;
export class BackgroundSizeResult {
    width: f64,
    height: f64,
}

export fn calculateBackgroundSize(styles: &CSSParsedDeclaration, layer_idx: usize, area_w: f64, area_h: f64, intrinsic_w: f64, intrinsic_h: f64): BackgroundSizeResult;
export class BackgroundRenderGeometry {
    area: Bounds,
    image_width: f64,
    image_height: f64,
    offset_x: f64,
    offset_y: f64,
    repeat: BackgroundRepeat,
}

export fn calculateBackgroundRendering(bounds: Bounds, styles: &CSSParsedDeclaration, layer_idx: usize, intrinsic_w: f64, intrinsic_h: f64): BackgroundRenderGeometry;
export enum BorderSide {
    Top,
    Right,
    Bottom,
    Left
}

export class BorderQuad {
    p0: PathSegment,
    p1: PathSegment,
    p2: PathSegment,
    p3: PathSegment,
}

export fn parsePathForBorder(curves: BoundCurves, side: BorderSide): BorderQuad;
export fn parsePathForBorderDoubleOuter(curves: BoundCurves, side: BorderSide): BorderQuad;
export fn parsePathForBorderDoubleInner(curves: BoundCurves, side: BorderSide): BorderQuad;
export fn getShadedBorderColor(base: Color, style: BorderStyle, side: BorderSide): Color;
export class ElementPaint {
    id: u32,
    container_id: u32,
    parent_paint: u32,
    curves: BoundCurves,
    effects: std.ArrayListUnmanaged(RenderEffect),
    list_marker: (&[]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StackingContext {
    id: u32,
    element_paint_id: u32,
    inline_level: std.ArrayListUnmanaged(u32),
    non_inline_level: std.ArrayListUnmanaged(u32),
    negative_z_index: std.ArrayListUnmanaged(u32),
    zero_or_auto_z_index: std.ArrayListUnmanaged(u32),
    positive_z_index: std.ArrayListUnmanaged(u32),
    non_positioned_floats: std.ArrayListUnmanaged(u32),
    non_positioned_inline_level: std.ArrayListUnmanaged(u32),
    fn init(id: u32, element_paint_id: u32): StackingContext;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StackingTree {
    paints: std.ArrayListUnmanaged(ElementPaint),
    contexts: std.ArrayListUnmanaged(StackingContext),
    root_stack_id: u32,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): StackingTree;
    fn deinit(_: auto);
    fn getEffectsForTarget(alloc: std.mem.Allocator, tree: &ContainerTree, paint_id: u32, target: u32): !std.ArrayListUnmanaged(RenderEffect);
}

export fn parseStackingContexts(alloc: std.mem.Allocator, tree: &ContainerTree): !StackingTree;
export class FontMetricResult {
    baseline: f64,
    middle: f64,
}

export class FontMetrics {
    scale: f64,
    fn init(): FontMetrics;
    fn getMetrics(font_size: f64): FontMetricResult;
}

export class CanvasState {
    global_alpha: f64,
    clip_bounds: Bounds?,
    transform: TransformMatrix,
}

export class Canvas2D {
    width: u32,
    height: u32,
    scale: f64,
    pixels: []u8,
    state: CanvasState,
    state_stack: std.ArrayListUnmanaged(CanvasState),
    draw_ops: usize,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, width: u32, height: u32, scale: f64): !Canvas2D;
    fn deinit(_: auto);
    fn save(_: auto): !void;
    fn restore(_: auto);
    fn setGlobalAlpha(_: auto, alpha: f64);
    fn setClipRect(_: auto, rect: Bounds);
    fn applyTransform(_: auto, mat: TransformMatrix);
    fn translate(_: auto, dx: f64, dy: f64);
    fn getPixel(x: u32, y: u32): Color;
    fn putPixelRaw(_: auto, x: i32, y: i32, color: Color);
    fn fillRect(_: auto, x: f64, y: f64, w: f64, h: f64, color: Color);
    fn drawLine(_: auto, x0: f64, y0: f64, x1: f64, y1: f64, color: Color, thickness: f64);
    fn fillQuadPath(_: auto, path: QuadPath, color: Color);
    fn fillLinearGradient(_: auto, area: Bounds, x0: f64, y0: f64, x1: f64, y1: f64, stops: &[]ColorStop);
    fn fillRadialGradient(_: auto, area: Bounds, cx: f64, cy: f64, rx: f64, ry: f64, stops: &[]ColorStop);
    fn drawText(_: auto, text: &[]u8, x: f64, y: f64, font_size: f64, color: Color, letter_spacing: f64);
    fn drawImageRgba(_: auto, src_w: u32, src_h: u32, src_pixels: &[]u8, dst_x: f64, dst_y: f64, dst_w: f64, dst_h: f64);
    fn countNonZeroPixels(): usize;
    fn toPpm(alloc: std.mem.Allocator): ![]u8;
}

export fn sampleGradientStops(stops: &[]ColorStop, t_in: f64): Color;
export fn boundsOfQuadPath(path: QuadPath): Bounds;
export class RenderOptions {
    background_color: Color?,
    scale: f64,
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

export class CanvasRenderer {
    options: RenderOptions,
    canvas: Canvas2D,
    font_metrics: FontMetrics,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, options: RenderOptions): !CanvasRenderer;
    fn deinit(_: auto);
    fn render(_: auto, ctx: &mut Context, tree: &ContainerTree): !void;
    fn applyEffects(_: auto, effects: &[]RenderEffect): !void;
    fn renderStack(_: auto, ctx: &mut Context, tree: &ContainerTree, st: &StackingTree, stack_id: u32): !void;
    fn renderNode(_: auto, ctx: &mut Context, tree: &ContainerTree, st: &StackingTree, paint_id: u32): !void;
    fn renderNodeBackgroundAndBorders(_: auto, ctx: &mut Context, tree: &ContainerTree, st: &StackingTree, paint_id: u32): !void;
    fn renderBorders(_: auto, c: &ElementContainer);
    fn renderNodeContent(_: auto, ctx: &mut Context, tree: &ContainerTree, st: &StackingTree, paint_id: u32): !void;
}

export class ForeignObjectRenderer {
    options: RenderOptions,
    canvas: Canvas2D,
    svg_output: []u8,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, options: RenderOptions): !ForeignObjectRenderer;
    fn deinit(_: auto);
    fn render(_: auto, doc: &DomDocument, root_dom_id: u32): !void;
}

export fn createForeignObjectSVG(alloc: std.mem.Allocator, doc: &DomDocument, root_id: u32, width: f64, height: f64, x: f64, y: f64): ![]u8;
export class Html2CanvasOptions {
    allow_taint: bool,
    background_color: (&[]u8)?,
    transparent_background: bool,
    foreign_object_rendering: bool,
    image_timeout: u32,
    logging: bool,
    proxy: (&[]u8)?,
    remove_container: bool,
    scale: f64?,
    use_cors: bool,
    width: f64?,
    height: f64?,
    x: f64,
    y: f64,
    scroll_x: f64?,
    scroll_y: f64?,
    window_width: f64?,
    window_height: f64?,
    ignore_tag: (&[]u8)?,
}

export class Html2CanvasResult {
    canvas: Canvas2D,
    svg_markup: []u8,
    cloned_nodes: usize,
    ignored_nodes: usize,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn parseBackgroundColor(alloc: std.mem.Allocator, doc: &DomDocument, target_id: u32, opts: Html2CanvasOptions): !Color;
export fn html2canvas(alloc: std.mem.Allocator, doc: &DomDocument, element_id: u32, opts: Html2CanvasOptions): !Html2CanvasResult;
