// Source: crates.io/emath@0.38.0 (https://github.com/emilk/egui/tree/main/crates/emath, MIT OR Apache-2.0) | Upstream LOC: 5179 -> CP LOC: 4284 (82.7%)
// Minimal 2D geometry, UI math, alignment, transforms, easing, and history library in pure CP.

export {
    Numeric,
    numericToF64,
    numericFromF64,
    numericIsIntegral,
} from "./numeric.cp";

export {
    FloatOrder,
    canonicalF32Bits,
    canonicalF64Bits,
    cmpF32Total,
    cmpF64Total,
    OrderedFloat,
    OrderedF32,
    OrderedF64,
    ordF32,
    ordF64,
} from "./ordered_float.cp";

export {
    Vec2b,
    vec2b,
} from "./vec2b.cp";

export {
    lerpF32,
    lerpF64,
    fastMidpointF32,
    fastMidpointF64,
    inverseLerpF32,
    inverseLerpF64,
    remapF32,
    remapF64,
    remapClampF32,
    remapClampF64,
    roundToDecimals,
    formatWithDecimalsInRange,
    formatWithMinimumDecimals,
    almostEqual,
    almostEqualF64,
    normalizedAngle,
    exponentialSmoothFactor,
    interpolationFactor,
    easeInEaseOut,
    clampF32,
    clampF64,
    atLeastF32,
    atMostF32,
    roundToPixelsF32,
    floorToPixelsF32,
    ceilToPixelsF32,
    fastRound,
    sqrF32,
    sqrF64,
} from "./math_ext.cp";

export {
    Vec2,
    vec2,
} from "./vec2.cp";

export {
    Pos2,
    pos2,
    vec2ToPos2,
} from "./pos2.cp";

export {
    Rangef,
    rangef,
} from "./range.cp";

export {
    Rot2,
} from "./rot2.cp";

export {
    Rect,
} from "./rect.cp";

export {
    Align,
    Align2,
    centerSizeInRect,
} from "./align.cp";

export {
    PivotPos,
    RectAlign,
} from "./rect_align.cp";

export {
    RectTransform,
} from "./rect_transform.cp";

export {
    TSTransform,
} from "./ts_transform.cp";

export {
    GUI_ROUNDING,
    roundUiF32,
    floorUiF32,
    ceilUiF32,
    roundUiVec2,
    floorUiVec2,
    ceilUiVec2,
    roundUiPos2,
    floorUiPos2,
    ceilUiPos2,
    roundUiRangef,
    floorUiRangef,
    ceilUiRangef,
    roundUiRect,
    floorUiRect,
    ceilUiRect,
    roundPosToPixels,
    roundPosToPixelCenter,
    roundVecToPixels,
    roundRectToPixels,
    roundRectToPixelCenter,
} from "./gui_rounding.cp";

export {
    Easing,
    linear,
    quadraticIn,
    quadraticOut,
    quadraticInOut,
    cubicIn,
    cubicOut,
    cubicInOut,
    sinIn,
    sinOut,
    sinInOut,
    circularIn,
    circularOut,
    circularInOut,
    exponentialIn,
    exponentialOut,
    exponentialInOut,
    backIn,
    backOut,
    backInOut,
    bounceIn,
    bounceOut,
    bounceInOut,
} from "./easing.cp";

export {
    HistoryEntry,
    History,
} from "./history.cp";

export {
    bestInRangeF64,
    bestInRangeF32,
} from "./smart_aim.cp";
