// Source: crates.io/bon@3.10.3 (https://github.com/elastio/bon, MIT OR Apache-2.0) | Upstream LOC: 566 -> CP LOC: 641 (113.3%)
//
// Pure-CP port of `bon` (crates.io/bon@3.10.3):
// Compile-time & runtime checked builder state machine, IsSet/IsUnset markers,
// ergonomic collection builders (bonVec, bonSet, MapBuilder, SetBuilder),
// cfg predicate evaluator, and builder attribute / IDE configuration metadata.

export {
    MemberState,
    SetMarker,
    UnsetMarker,
    IsSet,
    IsUnset,
    BuilderMember,
    BuilderState,
} from "./builder_state.cp";

export {
    BuilderErrorKind,
    BuilderDiagnostic,
    diagnosticMessageForKind,
} from "./better_errors.cp";

export {
    MapEntry,
    MapBuilder,
    SetBuilder,
    bonVec,
    bonSet,
} from "./collections.cp";

export {
    CfgPair,
    CfgContext,
    cfgEvalAll,
    cfgEvalAny,
    cfgEvalNot,
} from "./cfg_eval.cp";

export {
    VisibilityString,
    GeneratedItemConfig,
    OnRuleConfig,
    DeriveFlags,
    BuilderAttrConfig,
} from "./ide.cp";
