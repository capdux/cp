// Source: crates.io/av1-grain@0.5.0 (https://github.com/rust-av/av1-grain, BSD-2-Clause) | Upstream LOC: 2767 -> CP LOC: 2270 (82.0%)
//
// Helpers for generating, parsing, estimating, and diff-solving AV1 film grain data:
// - `types`:       `GrainTableSegment`, scaling points, AR coefficients, `PlaneU8`/`PlaneU16`/`FrameU8`
// - `create`:      BT.1886 & SMPTE ST 2084 (PQ) photon noise synthesis + `filmgrn1` table formatter
// - `parse`:       Strict `filmgrn1` AV1 film grain table parser
// - `estimate`:    Sobel edge-rejected Laplacian single-plane noise variance estimator
// - `solver_util`: Gaussian elimination (`linsolve`), matrix multiply, normalized cross-correlation, AR row extraction
// - `solver`:      `FlatBlockFinder`, `EquationSystem`, `NoiseStrengthLut`, `StrengthSolver`, `NoiseModel`
// - `diff`:        `DiffGenerator` stateful frame-diff grain table builder

export {
    NUM_Y_POINTS,
    NUM_UV_POINTS,
    NUM_Y_COEFFS,
    NUM_UV_COEFFS,
    DEFAULT_GRAIN_SEED,
    ScalingPoint,
    ScalingPointsY,
    ScalingPointsUv,
    ArCoeffsY,
    ArCoeffsUv,
    GrainTableSegment,
    Rational64,
    ChromaSubsampling,
    PlaneU8,
    PlaneU16,
    FrameU8,
    FrameU16,
    frameU16ToU8,
    planeU16ToU8,
} from "./types.cp";

export {
    TransferFunction,
    NoiseGenArgs,
    generatePhotonNoiseParams,
    generateLumaNoisePoints,
    formatGrainTable,
    writeGrainTable,
    formatFilmGrainSegment,
} from "./create.cp";

export {
    ParseErrorKind,
    ParseError,
    ParseGrainTableResult,
    parseGrainTable,
} from "./parse.cp";

export {
    estimatePlaneNoiseU8,
    estimatePlaneNoiseU16,
} from "./estimate.cp";

export {
    linsolve,
    multiplyMat,
    normalizedCrossCorrelation,
    ArCoord,
    buildArCoords,
    extractArRow,
    getBlockMean,
    getNoiseVar,
} from "./solver_util.cp";

export {
    BLOCK_SIZE,
    BLOCK_SIZE_SQUARED,
    LOW_POLY_NUM_PARAMS,
    NOISE_MODEL_LAG,
    BLOCK_NORMALIZATION,
    NoiseStatus,
    IndexAndScore,
    MAX_EQ_DIM,
    EquationSystem,
    NoiseStrengthLut,
    FlatBlockResult,
    FlatBlockFinder,
    StrengthSolver,
    NoiseModelState,
    NoiseModel,
} from "./solver.cp";

export {
    DiffErrorKind,
    DiffError,
    verifyDimensionsMatch,
    DiffGenerator,
} from "./diff.cp";
