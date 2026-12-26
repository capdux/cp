// Source: crates.io/skrifa@0.50.0 (https://github.com/googlefonts/fontations, MIT OR Apache-2.0) | Upstream LOC: 27190 -> CP LOC: 21764 (80.0%)
//
// Metadata reader, glyph metrics, variation space, color glyph painter
// (COLRv0/COLRv1), bitmap strikes, and TrueType/CFF/CFF2/VARC/autohint
// outline scaler.
//
// Ported 1:1 from `crates.io/skrifa@0.50.0` into 100% pure CP, reusing
// `packages/font-types` and `packages/read-fonts`.

// Re-export core scalar & font types from `font-types` and `read-fonts`.
export {
    Tag,
    Fixed,
    F2Dot14,
    F26Dot6,
    GlyphId,
    GlyphId16,
    NameId,
    BoundingBoxF32,
    BoundingBoxI32,
    PointI32,
    PointF32,
} from "../../font-types/src/index.cp";

export {
    FontRef,
    FontData,
    ReadError,
    ColorRecord,
    Extend,
    CompositeMode,
    FOREGROUND_COLOR_INDEX,
    MapVariant,
    CmapMapping,
    Cmap,
    OtFeatureSetting,
    hasGsubFeature,
    shapeGsubGlyphs,
} from "../../read-fonts/src/index.cp";

// Core metadata & font instance types
export {
    Stretch,
    StyleKind,
    Style,
    Weight,
    Attributes,
} from "./attribute.cp";

export {
    NormalizedCoord,
    Size,
    LocationRef,
    LOCATION_INLINE_CAP,
    Location,
} from "./instance.cp";

export {
    Setting,
    VariationSetting,
    FeatureSetting,
    variationSetting,
    featureSetting,
} from "./setting.cp";

export {
    DecyclerError,
    Decycler,
    DefaultDecycler,
    GlyphDecycler,
} from "./decycler.cp";

export {
    StringId,
    STRING_ID_COPYRIGHT_NOTICE,
    STRING_ID_FAMILY_NAME,
    STRING_ID_SUBFAMILY_NAME,
    STRING_ID_UNIQUE_ID,
    STRING_ID_FULL_NAME,
    STRING_ID_VERSION_STRING,
    STRING_ID_POSTSCRIPT_NAME,
    STRING_ID_TRADEMARK,
    STRING_ID_MANUFACTURER,
    STRING_ID_DESIGNER,
    STRING_ID_DESCRIPTION,
    STRING_ID_VENDOR_URL,
    STRING_ID_DESIGNER_URL,
    STRING_ID_LICENSE_DESCRIPTION,
    STRING_ID_LICENSE_URL,
    STRING_ID_TYPOGRAPHIC_FAMILY_NAME,
    STRING_ID_TYPOGRAPHIC_SUBFAMILY_NAME,
    STRING_ID_COMPATIBLE_FULL_NAME,
    STRING_ID_SAMPLE_TEXT,
    STRING_ID_POSTSCRIPT_CID_NAME,
    STRING_ID_WWS_FAMILY_NAME,
    STRING_ID_WWS_SUBFAMILY_NAME,
    STRING_ID_LIGHT_BACKGROUND_PALETTE,
    STRING_ID_DARK_BACKGROUND_PALETTE,
    STRING_ID_VARIATIONS_POSTSCRIPT_NAME_PREFIX,
    primaryLanguageSubtag,
    scoreBcp47Match,
    Chars,
    LocalizedString,
    LocalizedStrings,
} from "./string.cp";

export {
    Axis,
    AxisIter,
    AxisCollection,
    NamedInstance,
    NamedInstanceIter,
    NamedInstanceCollection,
} from "./variation.cp";

export {
    MappingIndex,
    Charmap,
    CharmapMappings,
} from "./charmap.cp";

export {
    GlyphNameSource,
    GlyphName,
    GlyphNames,
    GlyphNamePair,
    GlyphNamesIter,
} from "./glyph_name.cp";

export {
    BoundingBox,
    DecorationMetrics,
    Metrics,
    GlyphMetrics,
} from "./metrics.cp";

export {
    BitmapFormat,
    Origin,
    BitmapDataKind,
    BitmapData,
    BitmapGlyph,
    BitmapStrike,
    BitmapStrikes,
} from "./bitmap.cp";

export {
    MetadataProvider,
} from "./font.cp";

// Color glyphs (COLRv0 / COLRv1)
export {
    ColorError,
    ColorGlyphFormat,
    Transform,
    ColorStop,
    BrushKind,
    MAX_INLINE_COLOR_STOPS,
    Brush,
    ColorOpKind,
    ColorOp,
    ColorPainter,
    ColorGlyph,
    ColorGlyphCollection,
} from "./color/mod.cp";

export {
    ResolvedClipBox,
    ResolvedColorLine,
    ColrInstance,
} from "./color/instance.cp";

export {
    MAX_COLR_NESTING_DEPTH,
    traverseV0,
    traverseV1,
} from "./color/traversal.cp";

// Outline core, pen, errors, settings
export {
    DrawError,
    HintError,
    drawErrorMessage,
    hintErrorMessage,
} from "./outline/error.cp";

export {
    OutlineGlyphFormat,
    PathCommandKind,
    PathCommand,
    OutlinePen,
    ToPathPen,
    AdjustedMetrics,
    LcdLayout,
    SmoothMode,
    TargetKind,
    Target,
    HintingEngine,
    HintingModeKind,
    HintingMode,
    DrawSettings,
} from "./outline/path.cp";

export {
    UnscaledPoint,
    UnscaledOutline,
    emitUnscaledContour,
    emitScaledContoursF32,
    emitSingleContourF32,
    emitScaledContoursF26Dot6,
} from "./outline/unscaled.cp";

export {
    HintingInstance,
    OutlineGlyph,
    OutlineGlyphCollection,
} from "./outline/mod.cp";

// TrueType glyf & hinting VM
export { ScaledOutline } from "./outline/glyf/memory.cp";
export {
    applySimpleGlyphDeltas,
    computeCompositeGlyphDeltas,
    interpolateUntouchedContour1D,
} from "./outline/glyf/deltas.cp";
export { MAX_COMPOSITE_DEPTH, GlyfOutlines } from "./outline/glyf/mod.cp";
export { ProgramKind, MAX_CALL_STACK_DEPTH, CallRecord, CallStack, ProgramState } from "./outline/glyf/hint/call_stack.cp";
export { DEFAULT_VALUE_STACK_CAP, ValueStack } from "./outline/glyf/hint/value_stack.cp";
export {
    mulDiv,
    mul26Dot6,
    div26Dot6,
    mulFix,
    mulF2Dot14,
    dotProduct14,
    vectorLength,
    normalizeVector14,
    floor26Dot6,
    ceil26Dot6,
    round26Dot6,
    absI32,
} from "./outline/glyf/hint/math.cp";
export { RoundMode, RoundState } from "./outline/glyf/hint/round.cp";
export { ZonePointer, CoordAxis, UnitVector, GraphicsState } from "./outline/glyf/hint/graphics.cp";
export { TOUCH_X, TOUCH_Y, FLAG_ON_CURVE, Zone } from "./outline/glyf/hint/zone.cp";
export { Cvt, Storage, Definition, DefinitionMap } from "./outline/glyf/hint/cvt.cp";
export {
    inlineOperandBytes,
    skipConditionalBranch,
    scanFunctionBodyEnd,
    execPush,
    execCoreOpcode,
} from "./outline/glyf/hint/ops_arith.cp";
export { execOutlineOpcode } from "./outline/glyf/hint/ops_outline.cp";
export { MAX_VM_CYCLES, HintEngine } from "./outline/glyf/hint/engine.cp";

// PostScript CFF / CFF2 & stem hinter
export {
    MAX_STEM_HINTS,
    MAX_BLUE_ZONES,
    MAX_HINT_EDGES,
    FIXED_HALF,
    FIXED_ONE,
    FIXED_EPSILON,
    DEFAULT_BLUE_SCALE,
    DEFAULT_BLUE_SHIFT,
    DEFAULT_BLUE_FUZZ,
    fixedMul,
    fixedDiv,
    fixedRound,
    fixedFloor,
    fixedCeil,
    fixedFrac,
    fixedToF32,
    f32ToFixed,
    BlueZone,
    BlueZones,
    StemHint,
    HintMask,
    HintEdge,
    HintMap,
    HintParams,
    computeDarkeningAmount,
    HintState,
} from "./outline/cff/hint.cp";
export { CffSubfont, CffOutlines } from "./outline/cff/mod.cp";

// Autohinter
export {
    ScriptGroup,
    ScriptId,
    BlueProperty,
    BlueZoneSpec,
    ScriptClass,
    LATIN_BLUE_CAPS_TOP,
    LATIN_BLUE_CAPS_BOTTOM,
    LATIN_BLUE_ASCENDER,
    LATIN_BLUE_X_TOP,
    LATIN_BLUE_X_BOTTOM,
    LATIN_BLUE_DESCENDER,
    blueZoneSpecsForScript,
    ScriptRange,
    SCRIPT_RANGES,
    scriptForCodepoint,
    isNonBaseCodepoint,
    GlyphStyle,
    GlyphStyleMap,
} from "./outline/autohint/style.cp";
export {
    MAX_AUTOHINT_BLUES,
    MAX_AUTOHINT_WIDTHS,
    Scale,
    ScaledWidth,
    ScaledBlue,
    ScaledAxisMetrics,
    ScaledStyleMetrics,
    clusterWidths,
} from "./outline/autohint/metrics.cp";
export {
    Direction,
    AutohintPointFlags,
    AutohintPoint,
    AutohintContour,
    AutohintOutline,
} from "./outline/autohint/outline.cp";
export {
    SEGMENT_FLAG_ROUND,
    SEGMENT_FLAG_SERIF,
    SEGMENT_FLAG_DONE,
    INVALID_INDEX,
    Segment,
    Edge,
    AxisHints,
} from "./outline/autohint/topo.cp";
export {
    hintAxisEdges,
    alignEdgePoints,
    alignStrongPoints,
    alignWeakPoints,
    AutohintInstance,
} from "./outline/autohint/hint.cp";

// VARC & Unified Scaler
export {
    MAX_VARC_DEPTH,
    decomposedToAffine,
    evalMultiVarDeltas,
    emitTransformedPen,
    VarcOutlines,
} from "./outline/varc.cp";

export {
    Context,
    ScalerBuilder,
    Scaler,
} from "./scaler/mod.cp";

// Extended metadata, charmap, variation, bitmap, and SFNT builder exports
export {
    VerticalMetrics,
    CaretMetrics,
    GaspRecommendation,
    FontSummary,
} from "./metrics_ext.cp";

export {
    ReverseCharmap,
    ScriptCoverageProfile,
    FontHealthReport,
} from "./charmap_ext.cp";

export {
    ResolvedAxisLabel,
    matchStatAxisValue,
    NearestInstanceMatch,
    findNearestNamedInstance,
} from "./variation_ext.cp";

export {
    DecodedRgbaImage,
    PngHeaderInfo,
    decodeRawBitmapToRgba,
    resolveSbixDupeGlyph,
} from "./bitmap_decode.cp";

export {
    SfntTableEntry,
    computeTableChecksum,
    SfntBuilder,
} from "./font_builder.cp";

// Extended Color Glyph exports
export {
    MAX_BOUNDS_STACK,
    BoundsEvaluator,
    computeColorGlyphBounds,
} from "./color/bounds.cp";

export {
    PaletteResolver,
    compositeModeToCss,
    extendToSvgSpread,
    serializeColorOpsToSvg,
} from "./color/painter_svg.cp";

export {
    RgbaF32,
    applyExtend,
    sampleColorLine,
    sampleBrushAt,
    compositeRgba,
} from "./color/gradient.cp";

export {
    compositeFullRgba,
} from "./color/compositor.cp";

// Extended TrueType, CFF, Autohint, VARC & Rasterizer exports
export {
    DropoutMode,
    ClearTypeState,
    VectorAxis,
    ProjectionState,
    CowSlice,
} from "./outline/glyf/hint/cleartype.cp";

export {
    opcodeMnemonic,
    ProgramStats,
    disassembleBytecode,
} from "./outline/glyf/hint/diagnostics.cp";

export {
    DistanceColor,
    EngineCompensation,
    execGetVariation,
    execGetData,
    BytecodeBuilder,
} from "./outline/glyf/hint/var_hint.cp";

export {
    movePointClearType,
    computeMdrpDistance,
    computeMirpDistance,
    HintSnapshot,
    HintInstanceKey,
    HintEngineCache,
} from "./outline/glyf/hint/full_ops.cp";

export {
    OpcodeCategory,
    OpcodeSpec,
    opcodeSpec,
    estimatePeakStackDepth,
} from "./outline/glyf/hint/ops_full_table.cp";

export {
    TwilightZone,
    PhantomMetrics,
} from "./outline/glyf/hint/twilight.cp";

export {
    NormalizedFontMatrix,
    DarkeningParams,
} from "./outline/cff/matrix.cp";

export {
    CFF_STACK_MAX,
    CFF_MAX_SUBR_DEPTH,
    CffCharStringHinter,
} from "./outline/cff/charstring_hinter.cp";

export {
    execCff2Blend,
    execRCurveLine,
    execRLineCurve,
    execVvCurveTo,
    execHhCurveTo,
    execAlternatingCurveTo,
    execFlexOperator,
    execCffEscapeArith,
} from "./outline/cff/blend.cp";

export {
    StyleClassId,
    STYLE_CLASS_COUNT,
    StyleClass,
    STYLE_CLASSES,
    fullBlueZoneSpecs,
    styleClassForScriptAndFeature,
} from "./outline/autohint/scripts.cp";

export {
    EXTENDED_SCRIPT_RANGES,
    lookupExtendedScriptRange,
    isExtendedNonBase,
} from "./outline/autohint/unicode_ranges.cp";

export {
    extendedBlueZoneSpecs,
} from "./outline/autohint/script_blue_tables.cp";

export {
    BlueMeasurement,
    measureOutlineBlueExtremum,
    medianI32,
    UnscaledStyleMetrics,
} from "./outline/autohint/blues.cp";

export {
    ShaperMode,
    Shaper,
} from "./outline/autohint/shape.cp";

export {
    CJK_BLUE_TOP_INDEX,
    CJK_BLUE_BOTTOM_INDEX,
    CJK_BLUE_LEFT_INDEX,
    CJK_BLUE_RIGHT_INDEX,
    linkCjkSegments,
    hintCjkEdges,
    hintIndicEdgesTopToBottom,
} from "./outline/autohint/cjk.cp";

export {
    BlueZoneMatch,
    BlueZoneMatcher,
    AutohintDiagnostics,
} from "./outline/autohint/latin_metrics.cp";

export {
    HintedGlyphMetrics,
    StyleMetricsCache,
    AutohintContext,
} from "./outline/autohint/context.cp";

export {
    evaluateVarcCondition,
    mapVarcComponentLocation,
    applyVarcAxisValueDeltas,
} from "./outline/varc_conditions.cp";

export {
    TrueTypeScaler,
    PostScriptScaler,
    PathStats,
    evalQuad,
    evalCubic,
    analyzePath,
    flattenPath,
    pathsApproxEqual,
} from "./scaler/truetype.cp";

export {
    TextRunMetrics,
    OutlineCacheKey,
    CachedOutline,
    GlyphOutlineCache,
    matchBestFaceInFile,
} from "./scaler/cache.cp";

export {
    AlphaMask,
    Rasterizer,
} from "./outline/raster.cp";

export {
    RasterizedGlyph,
    rasterizeGlyph,
} from "./rasterize.cp";

export {
    quadTightBounds,
    cubicTightBounds,
    exactTightBounds,
    SplitQuad,
    splitQuad,
    elevateQuadToCubic,
    windingNumber,
    pointInOutline,
} from "./outline/bezier.cp";

export {
    HmtxEntry,
    NameTableEntry,
    Cmap4Segment,
    FvarAxisSpec,
    buildHeadTable,
    buildMaxpV10Table,
    buildHheaTable,
    buildHmtxTable,
    buildOs2V4Table,
    buildPostV3Table,
    buildNameTable,
    buildCmap4Table,
    buildSimpleRectGlyph,
    buildCompositeGlyphSingle,
    buildFvarTable,
    buildCpalTable,
    buildColrV0Table,
} from "./outline/table_builders.cp";

export {
    HintTraceEntry,
    HintTraceLog,
    runStandaloneWithTrace,
    HintedZoneCheck,
} from "./outline/glyf/hint/engine_ext.cp";

export {
    encodeCffDictInt,
    encodeCharStringInt,
    encodeCffIndex,
    buildCffRectCharString,
    buildMinimalCffTable,
} from "./outline/cff/builder.cp";
