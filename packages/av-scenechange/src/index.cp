// Source: crates.io/av-scenechange@0.25.0 (https://github.com/rust-av/av-scenechange, MIT AND BSD-2-Clause AND ISC) | Upstream LOC: 6087 -> CP LOC: 4907 (80.6%)
//
// Fast and accurate video scene change detector based on rav1e, built on `v-frame` and ported to pure CP.

export {
    CpuFeatureLevel,
    CpuFeatures,
    hasSse2,
    hasSsse3,
    hasSse4,
    hasAvx2,
    hasAvx512icl,
    hasNeon,
} from "./cpu.cp";

export {
    Rational32,
    floorLog2,
    ceilLog2,
    alignPowerOfTwo,
    alignPowerOfTwoAndShift,
    fastIdiv,
    clamp,
    ilogUsize,
    ilogU32,
    msb,
    roundShift,
    absDiffI32,
    absDiffI64,
    isqrtU64,
} from "./math.cp";

export {
    MI_SIZE_LOG2,
    MI_SIZE,
    MAX_MIB_SIZE_LOG2,
    MAX_MIB_SIZE,
    MAX_SB_SIZE_LOG2,
    MAX_SB_SIZE,
    MAX_MIB_MASK,
    BlockSize,
    BlockOffset,
    PlaneBlockOffset,
    TileBlockOffset,
    SuperBlockOffset,
} from "./data/block.cp";

export {
    SUPER_BLOCK_SHIFT,
    SUPER_BLOCK_SIZE,
    MI_SIZE_IN_SB,
    SuperBlockGrid,
} from "./data/superblock.cp";

export {
    ButterflyPair,
    butterfly,
    hadamard4x4,
    hadamard8x8,
    hadamard4x8,
    hadamard8x4,
    hadamardCost4x4,
    hadamardCost8x8,
    hadamardEnergy8x8,
} from "./data/hadamard.cp";

export {
    PredictionVariant,
    IntraMode,
    SM_WEIGHTS_8,
    computeDcValue8x8,
    predictDc8x8,
    predictV8x8,
    predictH8x8,
    predictPaeth8x8,
    predictSmooth8x8,
} from "./data/prediction.cp";

export {
    PlaneOffset,
    Rect,
    PlaneRegion,
    PlaneRegionMut,
    downscaleInPlace,
    downscale,
    planeMean,
    planeVariance,
    copyPlaneRegion,
} from "./data/plane.cp";

export {
    VideoDetails,
    Sequence,
    FrameInvariants,
    createSolidFrame,
    createGradientFrame,
    createCheckerFrame,
} from "./data/frame.cp";

export {
    MotionVector,
    MEStats,
    FrameMEStats,
    MotionEstimationSubsets,
    mvBits,
    mvCost,
    median3Mv,
} from "./data/motion.cp";

export {
    sadPlane,
    getSad,
    sadBlock,
    sad8x8U16,
    sad4x4U16,
    sadSubpelHalf,
    sadRowU8,
} from "./data/sad.cp";

export {
    satd4x4Region,
    satd8x8Region,
    satd4x8Region,
    satd8x4Region,
    getSatd,
    satd8x8U16,
    satd4x4U16,
    satdBlock,
} from "./data/satd.cp";

export {
    TileRect,
    TileMotionStatsMut,
    TileGrid,
} from "./data/tile.cp";

export {
    BLOCK_TO_PLANE_SHIFT,
    IMPORTANCE_BLOCK_TO_BLOCK_SHIFT,
    IMPORTANCE_BLOCK_SIZE,
    IMP_BLOCK_MV_UNITS_PER_PIXEL,
    IMP_BLOCK_SIZE_IN_MV_UNITS,
    IMP_BLOCK_DIFF_THRESHOLD,
    sum8x8Block,
    estimateImportanceBlockDifference,
    computeImportanceMap,
} from "./analyze/importance.cp";

export {
    INTRA_BLOCK_SIZE,
    IntraCostSummary,
    estimateIntraCosts,
    summarizeIntraCosts,
} from "./analyze/intra.cp";

export {
    MotionSearchResult,
    SearchBounds,
    evaluateCandidates,
    hexagonSearch,
    diamondSearch,
    subpelHalfRefine,
    estimateInterCosts,
} from "./analyze/inter.cp";

export {
    FAST_THRESHOLD,
    SceneDetectionSpeed,
    ScenecutResult,
    detectScaleFactor,
    deltaInPlanes,
    runFastScenecut,
} from "./analyze/fast.cp";

export {
    STANDARD_BIAS,
    runCostScenecut,
    evaluateAdaptiveScenecut,
} from "./analyze/standard.cp";

export {
    DetectionOptions,
    FrameAnalysisResult,
    FrameScoreEntry,
    DetectionResults,
    SceneChangeDetector,
    detectSceneChanges,
    Y4mHeader,
    parseY4mHeader,
} from "./analyze/detector.cp";

export {
    DirectionalMode,
    BestIntraModeResult,
    predictSmoothV8x8,
    predictSmoothH8x8,
    predictD45_8x8,
    predictD135_8x8,
    predictD67_8x8,
    predictD113_8x8,
    predictD157_8x8,
    predictD203_8x8,
    predictMode8x8,
    selectBestIntraMode8x8,
} from "./data/directional.cp";

export {
    SubpelFilterKind,
    SUBPEL_TAPS_REGULAR,
    SUBPEL_TAPS_SMOOTH,
    convolve8Tap,
    sampleEighthPelBilinear,
    interpolateBlock8x8,
    sadEighthPel8x8,
    satdEighthPel8x8,
} from "./data/subpel.cp";

export {
    MVSamplingMode,
    MotionPyramid,
    fullSearchBlock,
    subpelRefine8x8,
    estimateBlockPyramid,
} from "./analyze/pyramid.cp";

export {
    Y4mDecoder,
    encodeY4m,
    serializeResultsJson,
    CliConfig,
} from "./y4m.cp";
