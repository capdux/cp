// Type definitions for CP

export enum ProtocolErrorKind {
    None,
    Validation,
    Unsupported,
    Corruption,
    Transport,
    Io,
    OutOfMemory,
    UnexpectedEof,
    InvalidObjectId,
    UnknownLine,
    UnknownSection,
    InvalidRef,
    MissingMapping
}

export class ProtocolError {
    kind: ProtocolErrorKind,
    err_class: ErrorClass,
    io_kind: IoErrorKind,
    message: &[]u8,
    detail: &[]u8,
    owned_detail: ([]u8)?,
    fn ok(): ProtocolError;
    fn isOk(): bool;
    fn validation(msg: &[]u8, detail: &[]u8): ProtocolError;
    fn unsupported(msg: &[]u8, detail: &[]u8): ProtocolError;
    fn corruption(msg: &[]u8, detail: &[]u8): ProtocolError;
    fn invalidObjectId(msg: &[]u8): ProtocolError;
    fn unknownLine(detail: &[]u8): ProtocolError;
    fn unknownSection(detail: &[]u8): ProtocolError;
    fn unexpectedEof(msg: &[]u8): ProtocolError;
    fn outOfMemory(): ProtocolError;
    fn fromTransport(terr: TransportError): ProtocolError;
    fn isValidation(): bool;
    fn isUnsupported(): bool;
    fn isCorrupted(): bool;
    fn canRetry(): bool;
    fn canRetryLenient(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ProtocolUnitResult {
    ok: bool,
    err: ProtocolError,
    fn success(): ProtocolUnitResult;
    fn fail(err: ProtocolError): ProtocolUnitResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Feature {
    name: &[]u8,
    value: ([]u8)?,
    owned_value: bool,
    fn flag(name: &[]u8): Feature;
    fn withValue(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): Feature?;
    fn withBorrowedValue(name: &[]u8, value: &[]u8): Feature;
    fn toCommandCapability(): CommandCapability;
    fn clone(alloc: std.mem.Allocator): Feature?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FeatureList {
    items: std.ArrayListUnmanaged(Feature),
    fn init(): FeatureList;
    fn push(_: auto, alloc: std.mem.Allocator, feat: Feature): bool;
    fn contains(name: &[]u8): bool;
    fn valueOf(name: &[]u8): (&[]u8)?;
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ArgList {
    items: std.ArrayListUnmanaged([]u8),
    fn init(): ArgList;
    fn push(_: auto, alloc: std.mem.Allocator, arg: &[]u8): bool;
    fn contains(target: &[]u8): bool;
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Command {
    LsRefs,
    Fetch
}

export fn agent(alloc: std.mem.Allocator, raw_name: &[]u8): ([]u8)?;
export fn indicateEndOfInteraction(comptime R: type, comptime W: type, conn: &mut GitConnection(R, W), trace: bool): ProtocolUnitResult;
export fn SendFlushOnDrop(comptime R: type, comptime W: type): type;
export enum ProgressId {
    RemoteProgress
}

export class RemoteProgress {
    action: &[]u8,
    percent: u32?,
    step: usize?,
    max: usize?,
    fn fromBytes(line: &[]u8): RemoteProgress?;
    fn eql(other: RemoteProgress): bool;
}

export class ProgressSink {
    name: ([]u8)?,
    step: usize,
    max: usize?,
    failed: bool,
    fail_message: ([]u8)?,
    updates_count: usize,
    fn init(alloc: std.mem.Allocator, initial_name: (&[]u8)?): ProgressSink;
    fn formatProgressName(alloc: std.mem.Allocator, current: (&[]u8)?, action: &[]u8): ([]u8)?;
    fn setName(_: auto, alloc: std.mem.Allocator, new_name: &[]u8);
    fn fail(_: auto, alloc: std.mem.Allocator, msg: &[]u8);
    fn translateToProgress(_: auto, alloc: std.mem.Allocator, is_error: bool, text: &[]u8);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum RefKind {
    Peeled,
    Direct,
    Symbolic,
    Unborn
}

export class UnpackedRef {
    full_ref_name: &[]u8,
    target: ObjectId?,
    peeled: ObjectId?,
}

export class Ref {
    kind: RefKind,
    full_ref_name: []u8,
    target: ([]u8)?,
    tag: ObjectId?,
    object: ObjectId?,
    fn peeled(alloc: std.mem.Allocator, full_ref_name: &[]u8, tag: ObjectId, object: ObjectId): Ref?;
    fn direct(alloc: std.mem.Allocator, full_ref_name: &[]u8, object: ObjectId): Ref?;
    fn symbolic(alloc: std.mem.Allocator, full_ref_name: &[]u8, target: &[]u8, tag: ObjectId?, object: ObjectId): Ref?;
    fn unborn(alloc: std.mem.Allocator, full_ref_name: &[]u8, target: &[]u8): Ref?;
    fn unpack(): UnpackedRef;
    fn targetId(): ObjectId?;
    fn peeledId(): ObjectId?;
    fn symbolicTarget(): (&[]u8)?;
    fn clone(alloc: std.mem.Allocator): Ref?;
    fn eql(other: Ref): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InternalRefKind {
    Peeled,
    Direct,
    Symbolic,
    SymbolicForLookup
}

export class InternalRef {
    kind: InternalRefKind,
    path: []u8,
    target: ([]u8)?,
    tag: ObjectId?,
    object: ObjectId?,
    fn intoRef(_: auto): Ref;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SymrefLookupResult {
    ok: bool,
    refs: std.ArrayListUnmanaged(InternalRef),
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn symrefsFromCapabilities(alloc: std.mem.Allocator, capabilities: Capabilities): SymrefLookupResult;
export fn parseV1RefLine(alloc: std.mem.Allocator, num_initial_out_refs: usize, out_refs: &mut std.ArrayListUnmanaged(InternalRef), out_shallow: &mut std.ArrayListUnmanaged(ShallowUpdate), line: &[]u8): ProtocolUnitResult;
export class ParseV2RefResult {
    ok: bool,
    ref_item: Ref,
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseV2RefLine(alloc: std.mem.Allocator, line: &[]u8): ParseV2RefResult;
export class V1RefsResult {
    ok: bool,
    refs: std.ArrayListUnmanaged(Ref),
    shallow_updates: std.ArrayListUnmanaged(ShallowUpdate),
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn fromV1Refs(comptime R: type, alloc: std.mem.Allocator, reader: &mut ExtendedPacketReader(R), capabilities: Capabilities): V1RefsResult;
export class V2RefsResult {
    ok: bool,
    refs: std.ArrayListUnmanaged(Ref),
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn fromV2Refs(comptime R: type, alloc: std.mem.Allocator, reader: &mut ExtendedPacketReader(R)): V2RefsResult;
export class Handshake {
    server_protocol_version: Protocol,
    refs: std.ArrayListUnmanaged(Ref)?,
    v1_shallow_updates: std.ArrayListUnmanaged(ShallowUpdate)?,
    capabilities: Capabilities,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HandshakeResult {
    ok: bool,
    handshake: Handshake,
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn performHandshake(comptime R: type, comptime W: type, alloc: std.mem.Allocator, conn: &mut GitConnection(R, W), service: Service, extra_parameters: &[]ExtraParam, supported_versions: &[]Protocol): HandshakeResult;
export class RefPrefixes {
    prefixes: std.ArrayListUnmanaged([]u8),
    fn init(): RefPrefixes;
    fn add(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): bool;
    fn extend(_: auto, alloc: std.mem.Allocator, items: &[]&[]u8): bool;
    fn addFromRefspecStr(_: auto, alloc: std.mem.Allocator, raw_spec: &[]u8): bool;
    fn fromRefspecStrs(alloc: std.mem.Allocator, specs: &[]&[]u8): RefPrefixes;
    fn appendAsArgs(alloc: std.mem.Allocator, out_args: &mut ArgList): bool;
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LsRefsCommand {
    capabilities: Capabilities,
    features: FeatureList,
    arguments: ArgList,
    fn init(alloc: std.mem.Allocator, ref_prefixes: (&RefPrefixes)?, capabilities: Capabilities, agent_feat: Feature): LsRefsCommand;
    fn validate(alloc: std.mem.Allocator): ProtocolUnitResult;
    fn invoke(comptime R: type, comptime W: type, alloc: std.mem.Allocator, conn: &mut GitConnection(R, W), trace: bool): V2RefsResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PreparedV1 {
    on_into_read: MessageKind,
    retained_args: ArgList?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Arguments {
    features: FeatureList,
    args: ArgList,
    haves: ArgList,
    filter_supported: bool,
    shallow_supported: bool,
    deepen_since_supported: bool,
    deepen_not_supported: bool,
    deepen_relative_supported: bool,
    ref_in_want_supported: bool,
    supports_include_tag: bool,
    features_for_first_want: ArgList?,
    version: Protocol,
    trace: bool,
    fn init(alloc: std.mem.Allocator, version: Protocol, features: &[]Feature, trace: bool): Arguments;
    fn isEmpty(): bool;
    fn canUseFilter(): bool;
    fn canUseShallow(): bool;
    fn canUseDeepen(): bool;
    fn canUseDeepenSince(): bool;
    fn canUseDeepenNot(): bool;
    fn canUseDeepenRelative(): bool;
    fn canUseRefInWant(): bool;
    fn canUseIncludeTag(): bool;
    fn isStateless(transport_is_stateless: bool): bool;
    fn want(_: auto, alloc: std.mem.Allocator, id: ObjectId): bool;
    fn wantRef(_: auto, alloc: std.mem.Allocator, ref_path: &[]u8): bool;
    fn have(_: auto, alloc: std.mem.Allocator, id: ObjectId): bool;
    fn shallow(_: auto, alloc: std.mem.Allocator, id: ObjectId): bool;
    fn deepen(_: auto, alloc: std.mem.Allocator, depth: usize): bool;
    fn deepenSince(_: auto, alloc: std.mem.Allocator, seconds: SecondsSinceUnixEpoch): bool;
    fn deepenRelative(_: auto, alloc: std.mem.Allocator): bool;
    fn deepenNot(_: auto, alloc: std.mem.Allocator, ref_path: &[]u8): bool;
    fn filter(_: auto, alloc: std.mem.Allocator, spec: &[]u8): bool;
    fn useIncludeTag(_: auto, alloc: std.mem.Allocator): bool;
    fn addFeature(_: auto, alloc: std.mem.Allocator, feature: &[]u8): bool;
    fn prepareV1(_: auto, alloc: std.mem.Allocator, transport_is_stateful: bool, add_done_argument: bool): PreparedV1;
    fn send(_: auto, comptime R: type, comptime W: type, alloc: std.mem.Allocator, conn: &mut GitConnection(R, W), add_done_argument: bool): ExtendedPacketReader(R)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AcknowledgementKind {
    Common,
    Ready,
    Nak
}

export class AckParseResult {
    ok: bool,
    ack: Acknowledgement,
    err: ProtocolError,
}

export class Acknowledgement {
    kind: AcknowledgementKind,
    object_id: ObjectId?,
    fn common(oid: ObjectId): Acknowledgement;
    fn ready(): Acknowledgement;
    fn nak(): Acknowledgement;
    fn fromLine(line: &[]u8): AckParseResult;
    fn id(): ObjectId?;
    fn eql(other: Acknowledgement): bool;
}

export class ShallowUpdateParseResult {
    ok: bool,
    update: ShallowUpdate,
    err: ProtocolError,
}

export fn shallowUpdateFromLine(line: &[]u8): ShallowUpdateParseResult;
export class WantedRefParseResult {
    ok: bool,
    wanted_ref: WantedRef,
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class WantedRef {
    id: ObjectId,
    path: []u8,
    fn init(alloc: std.mem.Allocator, id: ObjectId, path: &[]u8): WantedRef?;
    fn fromLine(alloc: std.mem.Allocator, line: &[]u8): WantedRefParseResult;
    fn eql(other: WantedRef): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ResponseParseResult {
    ok: bool,
    response: Response,
    err: ProtocolError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Response {
    acks: std.ArrayListUnmanaged(Acknowledgement),
    shallows: std.ArrayListUnmanaged(ShallowUpdate),
    wanted_refs: std.ArrayListUnmanaged(WantedRef),
    has_pack: bool,
    fn init(): Response;
    fn hasPack(): bool;
    fn acknowledgements(): &[]Acknowledgement;
    fn shallowUpdates(): &[]ShallowUpdate;
    fn wantedRefs(): &[]WantedRef;
    fn appendV1ShallowUpdates(_: auto, alloc: std.mem.Allocator, updates: &[]ShallowUpdate): bool;
    fn checkRequiredFeatures(version: Protocol, features: &[]Feature): ProtocolUnitResult;
    fn parseV1AckOrShallowOrAssumePack(alloc: std.mem.Allocator, acks: &mut std.ArrayListUnmanaged(Acknowledgement), shallows: &mut std.ArrayListUnmanaged(ShallowUpdate), peeked_line: &[]u8): bool;
    fn fromLineReader(comptime R: type, alloc: std.mem.Allocator, version: Protocol, reader: &mut ExtendedPacketReader(R), client_expects_pack: bool, wants_to_negotiate: bool): ResponseParseResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ShallowKind {
    NoChange,
    DepthAtRemote,
    Deepen,
    Since,
    Exclude
}

export class Shallow {
    kind: ShallowKind,
    depth: u32,
    cutoff: GitTime?,
    exclude_refs: std.ArrayListUnmanaged([]u8),
    fn noChange(): Shallow;
    fn depthAtRemote(depth: u32): Shallow?;
    fn deepen(depth: u32): Shallow;
    fn since(cutoff: GitTime): Shallow;
    fn exclude(since_cutoff: GitTime?): Shallow;
    fn undo(): Shallow;
    fn addExcludeRef(_: auto, alloc: std.mem.Allocator, ref_name: &[]u8): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Tags {
    All,
    Included,
    None
}

export enum SourceKind {
    ObjectId,
    Ref
}

export class Source {
    kind: SourceKind,
    object_id: ObjectId,
    ref_item: Ref,
    fn fromObjectId(id: ObjectId): Source;
    fn fromRef(r: Ref): Source;
    fn asId(): ObjectId?;
    fn asTarget(): (&[]u8)?;
    fn peeledId(): ObjectId?;
    fn asName(): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SpecIndexKind {
    ExplicitInRemote,
    Implicit
}

export class SpecIndex {
    kind: SpecIndexKind,
    index: usize,
    fn explicit(idx: usize): SpecIndex;
    fn implicit(idx: usize): SpecIndex;
    fn implicitIndex(): usize?;
    fn eql(other: SpecIndex): bool;
}

export class Mapping {
    remote: Source,
    local: ([]u8)?,
    spec_index: SpecIndex,
    fn init(alloc: std.mem.Allocator, remote: Source, local: (&[]u8)?, spec_index: SpecIndex): Mapping?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ObjectHashResult {
    ok: bool,
    kind: HashKind,
    err: ProtocolError,
}

export fn extractObjectHash(capabilities: Capabilities): ObjectHashResult;
export fn explicitFetchRefspecsRequireMatch(refspecs: &[]&[]u8): bool;
export class RefMap {
    mappings: std.ArrayListUnmanaged(Mapping),
    refspecs: std.ArrayListUnmanaged([]u8),
    extra_refspecs: std.ArrayListUnmanaged([]u8),
    remote_refs: std.ArrayListUnmanaged(Ref),
    object_hash: HashKind,
    fn init(object_hash: HashKind): RefMap;
    fn isMissingRequiredMapping(alloc: std.mem.Allocator): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum NegotiateActionKind {
    NoChange,
    SkipToRefUpdate,
    MustNegotiate
}

export class NegotiateAction {
    kind: NegotiateActionKind,
    remote_ref_target_known: std.ArrayListUnmanaged(bool),
    fn noChange(): NegotiateAction;
    fn skipToRefUpdate(): NegotiateAction;
    fn mustNegotiate(target_known: std.ArrayListUnmanaged(bool)): NegotiateAction;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NegotiateRound {
    haves_sent: usize,
    in_vain: usize,
    haves_to_send: usize,
    previous_response_had_at_least_one_in_common: bool,
}

export class OneRoundState {
    haves_to_send: usize,
    in_vain: usize,
    seen_common: bool,
    rounds_completed: usize,
    fn init(): OneRoundState;
    fn nextHavesToSend(_: auto, is_stateless: bool): usize;
    fn recordRound(_: auto, haves_sent: usize, previous_response: (&Response)?): struct { round: NegotiateRound, is_done: bool };
}

export class FetchOptions {
    shallow_file: &[]u8,
    shallow: Shallow,
    tags: Tags,
    reject_shallow_remote: bool,
    fn defaultOptions(): FetchOptions;
}

export class NegotiateOutcome {
    action: NegotiateActionKind,
    rounds: std.ArrayListUnmanaged(NegotiateRound),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FetchOutcome {
    last_response: Response,
    negotiate: NegotiateOutcome,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

