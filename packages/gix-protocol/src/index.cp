// Source: crates.io/gix-protocol@0.69.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 3657 -> CP LOC: 3686 (100.8%)
//
// Git wire protocol V1/V2 implementation: command validation, handshake, ref advertisement parsing,
// `ls-refs`, `fetch` arguments & response parsing, refmap, negotiation primitives, and remote progress.
//
// Ported from `crates.io/gix-protocol@0.69.0`:
// - `error.cp`:           `ProtocolErrorKind`, `ProtocolError`, `ProtocolUnitResult`
// - `command.cp`:         `Command`, `Feature`, `FeatureList`, `ArgList`, `agent`, `indicateEndOfInteraction`, `SendFlushOnDrop`
// - `remote_progress.cp`: `ProgressId`, `RemoteProgress`, `ProgressSink`
// - `handshake.cp`:       `RefKind`, `UnpackedRef`, `Ref`, `InternalRef`, `symrefsFromCapabilities`, `parseV1RefLine`, `parseV2RefLine`, `fromV1Refs`, `fromV2Refs`, `Handshake`, `performHandshake`
// - `ls_refs.cp`:         `RefPrefixes`, `LsRefsCommand`
// - `fetch_arguments.cp`: `PreparedV1`, `Arguments`
// - `fetch_response.cp`:  `AcknowledgementKind`, `Acknowledgement`, `shallowUpdateFromLine`, `WantedRef`, `Response`
// - `fetch_refmap.cp`:    `ShallowKind`, `Shallow`, `Tags`, `SourceKind`, `Source`, `SpecIndexKind`, `SpecIndex`, `Mapping`, `extractObjectHash`, `RefMap`, `NegotiateAction`, `NegotiateRound`, `OneRoundState`, `FetchOptions`, `FetchOutcome`

export {
    ProtocolErrorKind,
    ProtocolError,
    ProtocolUnitResult,
} from "./error.cp";

export {
    LS_REFS_ARGUMENT_PREFIXES,
    FETCH_ARGUMENT_PREFIXES,
    FETCH_V1_FEATURES,
    FETCH_V2_FEATURES,
    Feature,
    FeatureList,
    ArgList,
    Command,
    agent,
    indicateEndOfInteraction,
    SendFlushOnDrop,
} from "./command.cp";

export {
    PROGRESS_ID_REMOTE_PROGRESS,
    ProgressId,
    RemoteProgress,
    ProgressSink,
} from "./remote_progress.cp";

export {
    RefKind,
    UnpackedRef,
    Ref,
    InternalRefKind,
    InternalRef,
    SymrefLookupResult,
    symrefsFromCapabilities,
    parseV1RefLine,
    ParseV2RefResult,
    parseV2RefLine,
    V1RefsResult,
    fromV1Refs,
    V2RefsResult,
    fromV2Refs,
    Handshake,
    HandshakeResult,
    performHandshake,
} from "./handshake.cp";

export {
    RefPrefixes,
    LsRefsCommand,
} from "./ls_refs.cp";

export {
    PreparedV1,
    Arguments,
} from "./fetch_arguments.cp";

export {
    AcknowledgementKind,
    AckParseResult,
    Acknowledgement,
    ShallowUpdateParseResult,
    shallowUpdateFromLine,
    WantedRefParseResult,
    WantedRef,
    ResponseParseResult,
    Response,
} from "./fetch_response.cp";

export {
    ShallowKind,
    Shallow,
    Tags,
    SourceKind,
    Source,
    SpecIndexKind,
    SpecIndex,
    Mapping,
    ObjectHashResult,
    extractObjectHash,
    explicitFetchRefspecsRequireMatch,
    RefMap,
    NegotiateActionKind,
    NegotiateAction,
    NegotiateRound,
    OneRoundState,
    FetchOptions,
    NegotiateOutcome,
    FetchOutcome,
} from "./fetch_refmap.cp";
