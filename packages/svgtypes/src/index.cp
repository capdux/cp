// Source: crates.io/svgtypes@0.16.2 (https://github.com/linebender/svgtypes, Apache-2.0 OR MIT) | Upstream LOC: 4379 -> CP LOC: 3563 (81.4%)
//
// svgtypes is a collection of parsers for SVG2 / SVG1.1 types.
// Supported SVG types:
// - <color>, <number>, <length>, <angle>, <viewBox>, <path>, <transform>,
//   <transform-origin>, <list-of-numbers>, <list-of-lengths>, <list-of-points>,
//   <filter-value-list>, <paint>, <preserveAspectRatio>, <enable-background>,
//   <IRI>, <FuncIRI>, <paint-order>, <font-family>, <font> shorthand,
//   <directional-position>.
//
// Ported 1:1 from crates.io/svgtypes@0.16.2.

export {
    SvgError,
    ParseErrorKind,
    ParseError,
} from "./error.cp";

export {
    isSign,
    isDigit,
    isHexDigit,
    isSpace,
    isAsciiIdent,
    isNonAsciiIdent,
    isNameStart,
    isNameChar,
    DecodedChar,
    decodeUtf8At,
    Stream,
    Number,
    NumberListParser,
} from "./stream.cp";

export {
    AngleUnit,
    Angle,
    parseAngle,
    parseListAngle,
    LengthUnit,
    Length,
    parseLength,
    parseListLength,
    LengthListParser,
    Align,
    AspectRatio,
    ViewBoxError,
    ViewBox,
    Point,
    PointsParser,
    DirectionalPosition,
    parseDirectionalPosition,
} from "./geometry.cp";

export {
    NamedColorEntry,
    NAMED_COLORS,
    lookupNamedColor,
} from "./colors.cp";

export {
    Color,
    tryParseColor,
    parseColor,
} from "./color.cp";

export {
    IRI,
    FuncIRI,
    parseIri,
    parseFuncIri,
    PaintFallback,
    PaintFuncIri,
    Paint,
    PaintOrderKind,
    PaintOrder,
    BackgroundRegion,
    EnableBackground,
} from "./paint.cp";

export {
    FontFamily,
    freeFontFamilies,
    parseFontFamilies,
    parseFontFamiliesStream,
    FontShorthand,
} from "./font.cp";

export {
    Transform,
    MatrixToken,
    TranslateToken,
    ScaleToken,
    AngleToken,
    TransformListToken,
    TransformListParser,
    TransformOriginError,
    TransformOrigin,
} from "./transform.cp";

export {
    DropShadowValue,
    FilterValue,
    FilterValueListParserError,
    FilterValueListParser,
} from "./filter_functions.cp";

export {
    PathMoveTo,
    PathLineTo,
    PathHLineTo,
    PathVLineTo,
    PathCurveTo,
    PathSmoothCurveTo,
    PathQuadratic,
    PathSmoothQuadratic,
    PathEllipticalArc,
    PathClosePath,
    PathSegment,
    PathParser,
    SimpleXY,
    SimpleCurveTo,
    SimpleQuadratic,
    SimplePathSegment,
    SimplifyingPathParser,
} from "./path.cp";
