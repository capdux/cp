// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/verify/index.cp — Unified Public Exports for `cap:verify`
// ============================================================================

export {
    ProofKind,
    FailureKind,
    StopReason,
    ExploreConfig,
    ExploreResult,
    exploreStateSpace,
} from "./model";

export {
    HistoryCall,
    LinearStepOut,
    LinearResult,
    checkLinearizable,
} from "./linear";

export {
    DiffReport,
    runDifferentialI64,
    runDifferentialBytes,
    BreakVerdict,
    BreakCheckResult,
    assertBreaks,
    checkBreaks,
    allMutantsCaught,
} from "./compare";

export {
    ReachKind,
    ReachSite,
    WatermarkDir,
    Watermark,
    ReachTracker,
    SwarmMask,
} from "./reach";

export {
    splitMix64Next,
    deriveTrialSeed,
    ChoiceTape,
    DecodedReplay,
    encodeReplayToken,
    decodeReplayToken,
    getEnvReplayToken,
    ShrinkStats,
    ShrinkResult,
    shrinkChoices,
    PropConfig,
    PropVerdict,
    PropReport,
    runProperty,
    checkProperty,
} from "../test_runner/property";
