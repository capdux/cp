// Source: crates.io/snow@0.10.3 (https://github.com/mcginty/snow, Apache-2.0 OR MIT) | Upstream LOC: 4370 -> CP LOC: 3721 (85.1%)
//
// Pure CP implementation of the Noise Protocol Framework (Revision 34).
// 1:1 port of `crates.io/snow@0.10.3`.

export {
    PSKLEN,
    CIPHERKEYLEN,
    TAGLEN,
    MAXHASHLEN,
    MAXBLOCKLEN,
    MAXMSGLEN,
    MAXDHLEN,
    MAX_HANDSHAKE_MESSAGES,
    MAX_TOKENS_PER_MSG,
    MAX_MODIFIERS,
    MAX_PSKS,
    MAX_NONCE,
} from "./constants.cp";

export {
    PatternProblem,
    InitStage,
    Prerequisite,
    StateProblem,
    SnowErrorKind,
    SnowError,
    SizeResult,
} from "./error.cp";

export {
    BaseChoice,
    DHChoice,
    CipherChoice,
    HashChoice,
    HandshakePattern,
    SUPPORTED_HANDSHAKE_PATTERNS,
    HandshakeModifierTag,
    HandshakeModifier,
    HandshakeModifierResult,
    HandshakeModifierList,
    ModifierListResult,
    HandshakeChoice,
    HandshakeChoiceResult,
    DhToken,
    TokenTag,
    Token,
    TokenList,
    HandshakeTokens,
    HandshakeTokensResult,
    NoiseParams,
    NoiseParamsResult,
} from "./params.cp";

export {
    Keypair,
    KeypairResult,
    NoiseRng,
    DhState,
    DhStateResult,
    CipherImpl,
    HashImpl,
    DefaultResolver,
} from "./crypto.cp";

export {
    ToggleDh,
    ToggleKeyBuf,
    constantTimeEq,
    zeroize,
    copySlices,
    validateNonce,
    patternNeedsLocalStaticKey,
    patternNeedsKnownRemotePubkey,
} from "./utils.cp";

export {
    CipherState,
    CipherStates,
    CipherStatesResult,
    StatelessCipherState,
    StatelessCipherStates,
} from "./cipherstate.cp";

export {
    SymmetricStateData,
    SymmetricStateCheckpoint,
    SymmetricState,
} from "./symmetricstate.cp";

export {
    TransportState,
    TransportStateResult,
} from "./transportstate.cp";

export {
    StatelessTransportState,
    StatelessTransportStateResult,
} from "./stateless_transportstate.cp";

export {
    PskSlot,
    HandshakeCheckpoint,
    RawSplitKeys,
    DhOutResult,
    HandshakeState,
    HandshakeStateResult,
} from "./handshakestate.cp";

export {
    Builder,
    BuilderResult,
} from "./builder.cp";

export {
    ResolverKind,
    RingResolver,
    FallbackResolver,
    PatternInfo,
    SessionPhase,
    NoiseSession,
    validatePatternName,
    supportedPatterns,
} from "./resolvers.cp";
