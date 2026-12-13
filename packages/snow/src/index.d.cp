// Type definitions for CP

export enum PatternProblem {
    None,
    TooFewParameters,
    TooManyParameters,
    UnsupportedHandshakeType,
    UnsupportedBaseType,
    UnsupportedHashType,
    UnsupportedDhType,
    UnsupportedCipherType,
    InvalidPsk,
    DuplicateModifier,
    UnsupportedModifier
}

export enum InitStage {
    None,
    ValidateKeyLengths,
    ValidatePskLengths,
    ValidateCipherTypes,
    GetRngImpl,
    GetDhImpl,
    GetCipherImpl,
    GetHashImpl,
    ValidatePskPosition,
    ParameterOverwrite
}

export enum Prerequisite {
    None,
    LocalPrivateKey,
    RemotePublicKey
}

export enum StateProblem {
    None,
    MissingKeyMaterial,
    MissingPsk,
    NotTurnToWrite,
    NotTurnToRead,
    HandshakeNotFinished,
    HandshakeAlreadyFinished,
    OneWay,
    Exhausted
}

export enum SnowErrorKind {
    None,
    Pattern,
    Init,
    Prereq,
    State,
    Input,
    Dh,
    Decrypt,
    Rng
}

export class SnowError {
    kind: SnowErrorKind,
    pattern: PatternProblem,
    init: InitStage,
    prereq: Prerequisite,
    state: StateProblem,
    fn ok(): SnowError;
    fn fromPattern(p: PatternProblem): SnowError;
    fn fromInit(s: InitStage): SnowError;
    fn fromPrereq(p: Prerequisite): SnowError;
    fn fromState(s: StateProblem): SnowError;
    fn input(): SnowError;
    fn dh(): SnowError;
    fn decrypt(): SnowError;
    fn rng(): SnowError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn eql(other: SnowError): bool;
    fn message(): &[]u8;
}

export class SizeResult {
    value: usize,
    err: SnowError,
    fn ok(v: usize): SizeResult;
    fn fail(e: SnowError): SizeResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum BaseChoice {
    Noise
}

export enum DHChoice {
    Curve25519,
    Curve448
}

export enum CipherChoice {
    ChaChaPoly,
    AESGCM
}

export enum HashChoice {
    SHA256,
    SHA512,
    Blake2s,
    Blake2b
}

export enum HandshakePattern {
    N,
    K,
    X,
    NN,
    NK,
    NX,
    XN,
    XK,
    XX,
    KN,
    KK,
    KX,
    IN,
    IK,
    IX
}

export enum HandshakeModifierTag {
    Fallback,
    Psk
}

export class HandshakeModifierResult {
    ok: bool,
    value: HandshakeModifier,
    err: SnowError,
}

export class HandshakeModifierList {
    items: [MAX_MODIFIERS]HandshakeModifier,
    len: usize,
    fn empty(): HandshakeModifierList;
    fn slice(): &[]HandshakeModifier;
    fn contains(m: HandshakeModifier): bool;
    fn hasFallback(): bool;
    fn hasPsk(): bool;
    fn push(_: auto, m: HandshakeModifier): SnowError;
    fn eql(other: HandshakeModifierList): bool;
    fn parse(s: &[]u8): ModifierListResult;
}

export class ModifierListResult {
    ok: bool,
    value: HandshakeModifierList,
    err: SnowError,
}

export class HandshakeChoice {
    pattern: HandshakePattern,
    modifiers: HandshakeModifierList,
    fn isOneWay(): bool;
    fn isFallback(): bool;
    fn hasPsk(): bool;
    fn eql(other: HandshakeChoice): bool;
    fn parse(s: &[]u8): HandshakeChoiceResult;
}

export class HandshakeChoiceResult {
    ok: bool,
    value: HandshakeChoice,
    err: SnowError,
}

export enum DhToken {
    Ee,
    Es,
    Se,
    Ss
}

export enum TokenTag {
    E,
    S,
    Dhee,
    Dhes,
    Dhse,
    Dhss,
    Psk
}

export class TokenList {
    items: [MAX_TOKENS_PER_MSG]Token,
    len: usize,
    fn empty(): TokenList;
    fn slice(): &[]Token;
    fn push(_: auto, t: Token);
    fn pushFront(_: auto, t: Token);
}

export class HandshakeTokens {
    premsg_pattern_i: TokenList,
    premsg_pattern_r: TokenList,
    msg_patterns: [MAX_HANDSHAKE_MESSAGES]TokenList,
    msg_count: usize,
    fn messages(): &[]TokenList;
    fn addMsg(_: auto, list: TokenList);
    fn fromChoice(choice: HandshakeChoice): HandshakeTokensResult;
}

export class HandshakeTokensResult {
    ok: bool,
    value: HandshakeTokens,
    err: SnowError,
}

export class NoiseParams {
    name_buf: [128]u8,
    name_len: usize,
    base: BaseChoice,
    handshake: HandshakeChoice,
    dh: DHChoice,
    cipher: CipherChoice,
    hash: HashChoice,
    fn name(): &[]u8;
    fn new(pattern_name: &[]u8, base: BaseChoice, handshake: HandshakeChoice, dh: DHChoice, cipher: CipherChoice, hash: HashChoice): NoiseParams;
    fn parse(s: &[]u8): NoiseParamsResult;
    fn eql(other: NoiseParams): bool;
}

export class NoiseParamsResult {
    ok: bool,
    value: NoiseParams,
    err: SnowError,
}

export class Keypair {
    priv_bytes: [MAXDHLEN]u8,
    pub_bytes: [MAXDHLEN]u8,
    len: usize,
    fn privateSlice(): &[]u8;
    fn publicSlice(): &[]u8;
}

export class KeypairResult {
    ok: bool,
    value: Keypair,
    err: SnowError,
}

export class NoiseRng {
    deterministic: bool,
    state: u64,
    fn system(): NoiseRng;
    fn seeded(seed: u64): NoiseRng;
    fn fillBytes(_: auto, out: []u8);
}

export class DhState {
    choice: DHChoice,
    privkey_buf: [MAXDHLEN]u8,
    pubkey_buf: [MAXDHLEN]u8,
    fn init(choice: DHChoice): DhStateResult;
    fn name(): &[]u8;
    fn pubLen(): usize;
    fn privLen(): usize;
    fn privkey(): &[]u8;
    fn pubkey(): &[]u8;
    fn set(_: auto, priv_key: &[]u8): SnowError;
    fn generate(_: auto, rng: &mut NoiseRng): SnowError;
    fn dh(remote_pub: &[]u8, out: []u8): SnowError;
}

export class DhStateResult {
    ok: bool,
    value: DhState,
    err: SnowError,
}

export class CipherImpl {
    choice: CipherChoice,
    key: [CIPHERKEYLEN]u8,
    fn init(choice: CipherChoice): CipherImpl;
    fn name(): &[]u8;
    fn set(_: auto, key: &[]u8);
    fn encrypt(nonce: u64, authtext: &[]u8, plaintext: &[]u8, out: []u8): SizeResult;
    fn decrypt(nonce: u64, authtext: &[]u8, ciphertext: &[]u8, out: []u8): SizeResult;
    fn rekey(_: auto);
}

export class HashImpl {
    choice: HashChoice,
    sha256: std.crypto.hash.sha2.Sha256,
    sha512: std.crypto.hash.sha2.Sha512,
    blake2s: std.crypto.hash.blake2.Blake2s256,
    blake2b: std.crypto.hash.blake2.Blake2b512,
    fn init(choice: HashChoice): HashImpl;
    fn name(): &[]u8;
    fn blockLen(): usize;
    fn hashLen(): usize;
    fn reset(_: auto);
    fn input(_: auto, data: &[]u8);
    fn result(_: auto, out: []u8);
    fn hmac(_: auto, key: &[]u8, data: &[]u8, out: []u8);
    fn hkdf(_: auto, chaining_key: &[]u8, input_key_material: &[]u8, outputs: usize, out1: []u8, out2: []u8, out3: []u8);
}

export class DefaultResolver {
    rng_seed: u64?,
    fn default(): DefaultResolver;
    fn deterministic(seed: u64): DefaultResolver;
    fn resolveRng(): NoiseRng;
    fn resolveDh(choice: DHChoice): DhStateResult;
    fn resolveHash(choice: HashChoice): HashImpl;
    fn resolveCipher(choice: CipherChoice): CipherImpl;
}

export class ToggleDh {
    inner: DhState,
    enabled: bool,
    fn on(state: DhState): ToggleDh;
    fn off(state: DhState): ToggleDh;
    fn isOn(): bool;
    fn enable(_: auto);
    fn disable(_: auto);
    fn get(_: auto): (&DhState)?;
    fn getMut(_: auto): (&mut DhState)?;
    fn pubLen(): usize;
    fn privLen(): usize;
    fn pubkey(): &[]u8;
    fn privkey(): &[]u8;
    fn dh(remote_pub: &[]u8, out: []u8): SnowError;
}

export class ToggleKeyBuf {
    inner: [MAXDHLEN]u8,
    enabled: bool,
    fn on(buf: [MAXDHLEN]u8): ToggleKeyBuf;
    fn off(buf: [MAXDHLEN]u8): ToggleKeyBuf;
    fn emptyOff(): ToggleKeyBuf;
    fn fromSliceOn(data: &[]u8): ToggleKeyBuf;
    fn isOn(): bool;
    fn enable(_: auto);
    fn disable(_: auto);
    fn slice(len: usize): (&[]u8)?;
    fn copyFrom(_: auto, src: &[]u8);
}

export fn constantTimeEq(a: &[]u8, b: &[]u8): bool;
export fn zeroize(buf: []u8);
export fn copySlices(src: &[]u8, dst: []u8);
export fn validateNonce(current: u64): SnowError;
export fn patternNeedsLocalStaticKey(pattern: HandshakePattern, initiator: bool): bool;
export fn patternNeedsKnownRemotePubkey(pattern: HandshakePattern, initiator: bool): bool;
export class CipherState {
    cipher: CipherImpl,
    n: u64,
    has_key: bool,
    fn new(cipher: CipherImpl): CipherState;
    fn fromChoice(c: CipherChoice): CipherState;
    fn name(): &[]u8;
    fn choice(): CipherChoice;
    fn hasKey(): bool;
    fn set(_: auto, key: &[]u8, n: u64);
    fn encryptAd(_: auto, authtext: &[]u8, plaintext: &[]u8, out: []u8): SizeResult;
    fn decryptAd(_: auto, authtext: &[]u8, ciphertext: &[]u8, out: []u8): SizeResult;
    fn rekey(_: auto);
    fn rekeyManually(_: auto, key: &[]u8);
    fn nonce(): u64;
    fn setNonce(_: auto, n_val: u64);
    fn intoStateless(): StatelessCipherState;
    fn clear(_: auto);
}

export class CipherStates {
    c0: CipherState,
    c1: CipherState,
    fn new(initiator: CipherState, responder: CipherState): CipherStatesResult;
    fn rekeyInitiator(_: auto);
    fn rekeyInitiatorManually(_: auto, key: &[]u8);
    fn rekeyResponder(_: auto);
    fn rekeyResponderManually(_: auto, key: &[]u8);
    fn intoStateless(): StatelessCipherStates;
    fn clear(_: auto);
}

export class CipherStatesResult {
    ok: bool,
    value: CipherStates,
    err: SnowError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class StatelessCipherState {
    cipher: CipherImpl,
    has_key: bool,
    fn fromCipherState(other: CipherState): StatelessCipherState;
    fn name(): &[]u8;
    fn hasKey(): bool;
    fn encryptAd(nonce: u64, authtext: &[]u8, plaintext: &[]u8, out: []u8): SizeResult;
    fn decryptAd(nonce: u64, authtext: &[]u8, ciphertext: &[]u8, out: []u8): SizeResult;
    fn rekey(_: auto);
    fn rekeyManually(_: auto, key: &[]u8);
    fn clear(_: auto);
}

export class StatelessCipherStates {
    c0: StatelessCipherState,
    c1: StatelessCipherState,
    fn fromCipherStates(other: CipherStates): StatelessCipherStates;
    fn rekeyInitiator(_: auto);
    fn rekeyInitiatorManually(_: auto, key: &[]u8);
    fn rekeyResponder(_: auto);
    fn rekeyResponderManually(_: auto, key: &[]u8);
    fn clear(_: auto);
}

export class SymmetricStateData {
    h: [MAXHASHLEN]u8,
    ck: [MAXHASHLEN]u8,
    has_key: bool,
    cipher_key: [CIPHERKEYLEN]u8,
    fn default(): SymmetricStateData;
    fn clear(_: auto);
}

export class SymmetricStateCheckpoint {
    inner: SymmetricStateData,
    cipher_n: u64,
}

export class SymmetricState {
    cipherstate: CipherState,
    hasher: HashImpl,
    inner: SymmetricStateData,
    fn new(cipherstate: CipherState, hasher: HashImpl): SymmetricState;
    fn initialize(_: auto, handshake_name: &[]u8);
    fn mixKey(_: auto, data: &[]u8);
    fn mixHash(_: auto, data: &[]u8);
    fn mixKeyAndHash(_: auto, data: &[]u8);
    fn hasKey(): bool;
    fn encryptAndMixHash(_: auto, plaintext: &[]u8, out: []u8): SizeResult;
    fn decryptAndMixHash(_: auto, data: &[]u8, out: []u8): SizeResult;
    fn split(_: auto, child1: &mut CipherState, child2: &mut CipherState);
    fn splitRaw(_: auto, out1: []u8, out2: []u8);
    fn handshakeHash(): &[]u8;
    fn chainingKey(): &[]u8;
    fn hashLen(): usize;
    fn checkpoint(): SymmetricStateCheckpoint;
    fn restore(_: auto, cp: SymmetricStateCheckpoint);
    fn clear(_: auto);
}

export class TransportState {
    cipherstates: CipherStates,
    pattern: HandshakePattern,
    pub_len: usize,
    rs: ToggleKeyBuf,
    initiator: bool,
    fn fromParts(cipherstates: CipherStates, pattern: HandshakePattern, pub_len: usize, rs: ToggleKeyBuf, initiator: bool): TransportState;
    fn getRemoteStatic(): (&[]u8)?;
    fn writeMessage(_: auto, payload: &[]u8, message: []u8): SizeResult;
    fn writeMessageWithAdditionalData(_: auto, authtext: &[]u8, plaintext: &[]u8, message: []u8): SizeResult;
    fn readMessage(_: auto, message: &[]u8, payload: []u8): SizeResult;
    fn readMessageWithAdditionalData(_: auto, authtext: &[]u8, ciphertext: &[]u8, payload: []u8): SizeResult;
    fn rekeyOutgoing(_: auto);
    fn rekeyIncoming(_: auto);
    fn rekeyManually(_: auto, initiator_key: (&[]u8)?, responder_key: (&[]u8)?);
    fn rekeyInitiatorManually(_: auto, key: &[]u8);
    fn rekeyResponderManually(_: auto, key: &[]u8);
    fn setReceivingNonce(_: auto, nonce: u64);
    fn setSendingNonce(_: auto, nonce: u64);
    fn receivingNonce(): u64;
    fn sendingNonce(): u64;
    fn isInitiator(): bool;
    fn handshakePattern(): HandshakePattern;
    fn maxPlaintextLen(): usize;
    fn clear(_: auto);
}

export class TransportStateResult {
    ok: bool,
    value: TransportState,
    err: SnowError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class StatelessTransportState {
    cipherstates: StatelessCipherStates,
    pattern: HandshakePattern,
    pub_len: usize,
    rs: ToggleKeyBuf,
    initiator: bool,
    fn fromParts(cipherstates: CipherStates, pattern: HandshakePattern, pub_len: usize, rs: ToggleKeyBuf, initiator: bool): StatelessTransportState;
    fn getRemoteStatic(): (&[]u8)?;
    fn writeMessage(nonce: u64, payload: &[]u8, message: []u8): SizeResult;
    fn writeMessageWithAdditionalData(nonce: u64, authtext: &[]u8, plaintext: &[]u8, message: []u8): SizeResult;
    fn readMessage(nonce: u64, ciphertext: &[]u8, payload: []u8): SizeResult;
    fn readMessageWithAdditionalData(nonce: u64, authtext: &[]u8, ciphertext: &[]u8, payload: []u8): SizeResult;
    fn rekeyOutgoing(_: auto);
    fn rekeyIncoming(_: auto);
    fn rekeyManually(_: auto, initiator_key: (&[]u8)?, responder_key: (&[]u8)?);
    fn rekeyInitiatorManually(_: auto, key: &[]u8);
    fn rekeyResponderManually(_: auto, key: &[]u8);
    fn isInitiator(): bool;
    fn handshakePattern(): HandshakePattern;
    fn maxPlaintextLen(): usize;
    fn clear(_: auto);
}

export class StatelessTransportStateResult {
    ok: bool,
    value: StatelessTransportState,
    err: SnowError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class PskSlot {
    present: bool,
    key: [PSKLEN]u8,
    fn empty(): PskSlot;
    fn fromSlice(data: &[]u8): PskSlot;
}

export class HandshakeCheckpoint {
    rs: ToggleKeyBuf,
    re: ToggleKeyBuf,
    symmetric_state: SymmetricStateCheckpoint,
}

export class RawSplitKeys {
    initiator_to_responder: [CIPHERKEYLEN]u8,
    responder_to_initiator: [CIPHERKEYLEN]u8,
}

export class DhOutResult {
    ok: bool,
    bytes: [MAXDHLEN]u8,
    err: SnowError,
}

export class HandshakeState {
    rng: NoiseRng,
    symmetricstate: SymmetricState,
    cipherstates: CipherStates,
    s: ToggleDh,
    e: ToggleDh,
    fixed_ephemeral: bool,
    rs: ToggleKeyBuf,
    re: ToggleKeyBuf,
    initiator: bool,
    params: NoiseParams,
    psks: [MAX_PSKS]PskSlot,
    my_turn: bool,
    message_patterns: [MAX_HANDSHAKE_MESSAGES]TokenList,
    msg_count: usize,
    pattern_position: usize,
    fn new(rng: NoiseRng, cipherstate: CipherState, hasher: HashImpl, s: ToggleDh, e: ToggleDh, fixed_ephemeral: bool, rs: ToggleKeyBuf, re: ToggleKeyBuf, initiator: bool, params: NoiseParams, psks: [MAX_PSKS]PskSlot, prologue: &[]u8, cipherstates: CipherStates): HandshakeStateResult;
    fn dhLen(): usize;
    fn pubLen(): usize;
    fn performDh(token: DhToken): DhOutResult;
    fn wasWritePayloadEncrypted(): bool;
    fn writeMessage(_: auto, payload: &[]u8, message: []u8): SizeResult;
    fn writeMessageInner(_: auto, payload: &[]u8, message: []u8): SizeResult;
    fn readMessage(_: auto, message: &[]u8, payload: []u8): SizeResult;
    fn readMessageInner(_: auto, message: &[]u8, payload: []u8): SizeResult;
    fn setPsk(_: auto, location: usize, key: &[]u8): SnowError;
    fn getRemoteStatic(): (&[]u8)?;
    fn getRemoteEphemeral(): (&[]u8)?;
    fn getHandshakeHash(): &[]u8;
    fn isInitiator(): bool;
    fn isHandshakeFinished(): bool;
    fn isMyTurn(): bool;
    fn patternPosition(): usize;
    fn remainingMessages(): usize;
    fn nextMessageOverhead(): usize;
    fn dangerouslyGetRawSplit(_: auto): RawSplitKeys;
    fn intoTransportMode(): TransportStateResult;
    fn intoStatelessTransportMode(): StatelessTransportStateResult;
    fn checkpoint(): HandshakeCheckpoint;
    fn restore(_: auto, cp: HandshakeCheckpoint);
    fn clear(_: auto);
}

export class HandshakeStateResult {
    ok: bool,
    value: HandshakeState,
    err: SnowError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export class Builder {
    params: NoiseParams,
    resolver: DefaultResolver,
    has_s: bool,
    s_buf: [MAXDHLEN]u8,
    s_len: usize,
    has_e_fixed: bool,
    e_fixed_buf: [MAXDHLEN]u8,
    e_fixed_len: usize,
    has_rs: bool,
    rs_buf: [MAXDHLEN]u8,
    rs_len: usize,
    psks: [MAX_PSKS]PskSlot,
    has_plog: bool,
    plog_buf: [256]u8,
    plog_len: usize,
    plog_slice: (&[]u8)?,
    fn new(params: NoiseParams): Builder;
    fn fromPatternStr(pattern_str: &[]u8): BuilderResult;
    fn withResolver(params: NoiseParams, resolver: DefaultResolver): Builder;
    fn psk(_: auto, location: u8, key: &[]u8): SnowError;
    fn localPrivateKey(_: auto, key: &[]u8): SnowError;
    fn fixedEphemeralKeyForTestingOnly(_: auto, key: &[]u8): SnowError;
    fn prologue(_: auto, data: &[]u8): SnowError;
    fn remotePublicKey(_: auto, pub_key: &[]u8): SnowError;
    fn generateKeypair(): KeypairResult;
    fn buildInitiator(): HandshakeStateResult;
    fn buildResponder(): HandshakeStateResult;
    fn build(initiator: bool): HandshakeStateResult;
    fn keypairEql(a: Keypair, b: Keypair): bool;
}

export class BuilderResult {
    ok: bool,
    value: Builder,
    err: SnowError,
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum ResolverKind {
    Default,
    Ring,
    Fallback,
    Deterministic
}

export class RingResolver {
    rng_seed: u64?,
    fn default(): RingResolver;
    fn deterministic(seed: u64): RingResolver;
    fn resolveRng(): NoiseRng;
    fn resolveDh(choice: DHChoice): DhStateResult;
    fn resolveHash(choice: HashChoice): HashImpl?;
    fn resolveCipher(choice: CipherChoice): CipherImpl?;
    fn supportsHash(choice: HashChoice): bool;
    fn supportsDh(choice: DHChoice): bool;
}

export class FallbackResolver {
    primary: RingResolver,
    fallback: DefaultResolver,
    fn new(primary: RingResolver, fallback: DefaultResolver): FallbackResolver;
    fn default(): FallbackResolver;
    fn resolveRng(): NoiseRng;
    fn resolveDh(choice: DHChoice): DhStateResult;
    fn resolveHash(choice: HashChoice): HashImpl;
    fn resolveCipher(choice: CipherChoice): CipherImpl;
    fn toDefaultResolver(): DefaultResolver;
}

export class PatternInfo {
    pattern: HandshakePattern,
    name: &[]u8,
    is_one_way: bool,
    initiator_needs_static: bool,
    responder_needs_static: bool,
    initiator_needs_remote_static: bool,
    responder_needs_remote_static: bool,
    message_count: usize,
    fn of(pattern: HandshakePattern): PatternInfo;
    fn fromName(name: &[]u8): PatternInfo?;
}

export enum SessionPhase {
    Handshake,
    Transport,
    StatelessTransport
}

export class NoiseSession {
    phase: SessionPhase,
    handshake: HandshakeState,
    transport: TransportState,
    stateless: StatelessTransportState,
    fn fromHandshake(hs: HandshakeState): NoiseSession;
    fn isHandshake(): bool;
    fn isTransport(): bool;
    fn isStatelessTransport(): bool;
    fn isHandshakeFinished(): bool;
    fn isInitiator(): bool;
    fn getRemoteStatic(): (&[]u8)?;
    fn getHandshakeHash(): &[]u8;
    fn writeMessage(_: auto, payload: &[]u8, out: []u8): SizeResult;
    fn readMessage(_: auto, message: &[]u8, out: []u8): SizeResult;
    fn intoTransportMode(_: auto): SnowError;
    fn intoStatelessTransportMode(_: auto): SnowError;
    fn clear(_: auto);
}

export fn validatePatternName(s: &[]u8): SnowError;
export fn supportedPatterns(): &[]HandshakePattern;
