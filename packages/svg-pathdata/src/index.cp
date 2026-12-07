// Source: npm/svg-pathdata@9.0.0 (https://github.com/nfroidure/svg-pathdata, MIT) | Upstream LOC: 2120 -> CP LOC: 1814 (85.6%)

export {
    CLOSE_PATH,
    MOVE_TO,
    HORIZ_LINE_TO,
    VERT_LINE_TO,
    LINE_TO,
    CURVE_TO,
    SMOOTH_CURVE_TO,
    QUAD_TO,
    SMOOTH_QUAD_TO,
    ARC,
    LINE_COMMANDS,
    DRAWING_COMMANDS,
    SvgPathError,
    commandArgCount,
    Point,
    Bounds,
    SVGCommand,
} from "./types.cp";

export {
    PI,
    DEG,
    Roots2,
    Points2,
    rotate,
    annotateArcCommand,
    intersectionUnitCircleLine,
    lerp,
    arcAt,
    bezierRoot,
    bezierAt,
    a2c,
    arePointsCollinear,
} from "./mathUtils.cp";

export { encodeSVGPath } from "./encoder.cp";
export { SVGPathDataParser } from "./parser.cp";

export {
    PathTracker,
    roundCommands,
    toAbsCommands,
    toRelCommands,
    normalizeHVZCommands,
    normalizeSTCommands,
    qtToCCommands,
    sanitizeCommands,
    matrixCommands,
    rotateCommands,
    translateCommands,
    scaleCommands,
    skewXCommands,
    skewYCommands,
    xAxisSymmetryCommands,
    yAxisSymmetryCommands,
    aToCCommands,
    annotateArcsCommands,
    calculateBounds,
    removeCollinearCommands,
    reversePathCommands,
} from "./transformers.cp";

export { parseSVGPath, SVGPathData } from "./pathData.cp";
export { createEllipse, createRect, createPolyline, createPolygon } from "./shapes.cp";
