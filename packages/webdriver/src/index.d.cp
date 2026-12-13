// Type definitions for CP

export enum BidiErrorCode {
    InvalidArgument,
    InvalidSelector,
    InvalidSessionId,
    NoSuchAlert,
    NoSuchHandle,
    NoSuchHistoryEntry,
    NoSuchNode,
    NoSuchNetworkCollector,
    NoSuchNetworkData,
    NoSuchRequest,
    NoSuchScript,
    NoSuchFrame,
    NoSuchUserContext,
    SessionNotCreated,
    UnableToCaptureScreen,
    UnableToSetFileInput,
    UnableToSetCookie,
    UnsupportedOperation,
    UnknownCommand,
    UnknownError
}

export class BidiError {
    code: BidiErrorCode,
    message: &[]u8,
    stacktrace: &[]u8,
    fn init(code: BidiErrorCode, message: &[]u8): BidiError;
    fn withStacktrace(code: BidiErrorCode, message: &[]u8, stacktrace: &[]u8): BidiError;
}

export enum BidiMessageKind {
    Command,
    SuccessResponse,
    ErrorResponse,
    Event
}

export class BidiCommand {
    id: u64,
    method: &[]u8,
    params: JsonValue,
    channel: (&[]u8)?,
}

export class BidiCommandResponse {
    id: u64,
    result: JsonValue,
    channel: (&[]u8)?,
}

export class BidiErrorResponse {
    id: u64?,
    code: BidiErrorCode,
    message: &[]u8,
    stacktrace: &[]u8,
    channel: (&[]u8)?,
}

export class BidiEvent {
    method: &[]u8,
    params: JsonValue,
    channel: (&[]u8)?,
}

export class BidiMessage {
    kind: BidiMessageKind,
    command: BidiCommand,
    response: BidiCommandResponse,
    error_response: BidiErrorResponse,
    event: BidiEvent,
    fn isCommand(): bool;
    fn isSuccess(): bool;
    fn isError(): bool;
    fn isEvent(): bool;
}

export enum BidiDomain {
    Session,
    BrowsingContext,
    Script,
    Network,
    Input,
    Storage,
    Log,
    Browser,
    Emulation,
    Permissions,
    Unknown
}

export class BidiCommandSpec {
    method: &[]u8,
    domain: BidiDomain,
    requires_session: bool,
    is_automation: bool,
    is_input: bool,
}

export class BidiProtocolRegistry {
    fn isKnownSessionCommand(method: &[]u8): bool;
    fn isKnownCommand(method: &[]u8): bool;
    fn isAutomationCommand(method: &[]u8): bool;
    fn isInputCommand(method: &[]u8): bool;
    fn lookupCommand(method: &[]u8): BidiCommandSpec?;
    fn isSupportedEventName(event: &[]u8): bool;
    fn unrollEventName(allocator: std.mem.Allocator, event: &[]u8): ![]&[]u8;
    fn isRuntimeSourceEvent(event: &[]u8): bool;
    fn isNetworkEvent(event: &[]u8): bool;
    fn isDownloadEvent(event: &[]u8): bool;
}

export fn bidiUserContextFromBrowserContextId(browser_context_id: (&[]u8)?): &[]u8;
export fn bidiUserContextToBrowserContextId(user_context: &[]u8): (&[]u8)?;
export fn jsonNull(): JsonValue;
export fn jsonBool(v: bool): JsonValue;
export fn jsonNumber(v: f64): JsonValue;
export fn jsonInt(v: i64): JsonValue;
export fn jsonUint(v: u64): JsonValue;
export fn jsonStr(s: &[]u8): JsonValue;
export fn jsonArray(items: []JsonValue): JsonValue;
export fn jsonObject(fields: []JsonField): JsonValue;
export fn jsonEmptyObject(): JsonValue;
export fn jsonEmptyArray(): JsonValue;
export class JsonObjectBuilder {
    allocator: std.mem.Allocator,
    fields: std.ArrayListUnmanaged(JsonField),
    fn init(allocator: std.mem.Allocator): JsonObjectBuilder;
    fn put(_: auto, key: &[]u8, value: JsonValue): !void;
    fn putStr(_: auto, key: &[]u8, value: &[]u8): !void;
    fn putBool(_: auto, key: &[]u8, value: bool): !void;
    fn putUint(_: auto, key: &[]u8, value: u64): !void;
    fn putInt(_: auto, key: &[]u8, value: i64): !void;
    fn putNull(_: auto, key: &[]u8): !void;
    fn build(_: auto): !JsonValue;
}

export fn bidiMessageWithChannel(allocator: std.mem.Allocator, message: JsonValue, channel: (&[]u8)?): !JsonValue;
export fn jsonAsExactUint(v: JsonValue): u64?;
export fn jsonAsExactInt(v: JsonValue): i64?;
export class BidiBytesValue {
    is_base64: bool,
    value: &[]u8,
}

export class BytesValueResult {
    ok: bool,
    bytes: BidiBytesValue,
    err: BidiError,
}

export fn parseBytesValue(val: JsonValue): BytesValueResult;
export fn encodeBytesValue(allocator: std.mem.Allocator, bv: BidiBytesValue): !JsonValue;
export class CommandParseResult {
    ok: bool,
    command: BidiCommand,
    err: BidiError,
}

export class MessageParseResult {
    ok: bool,
    message: BidiMessage,
    err: BidiError,
}

export fn parseBidiCommandValue(val: JsonValue): CommandParseResult;
export fn parseBidiCommandJson(allocator: std.mem.Allocator, raw: &[]u8): CommandParseResult;
export fn parseBidiMessageValue(val: JsonValue): MessageParseResult;
export fn parseBidiMessageJson(allocator: std.mem.Allocator, raw: &[]u8): MessageParseResult;
export fn buildCommandValue(allocator: std.mem.Allocator, cmd: BidiCommand): !JsonValue;
export fn successResponseValue(allocator: std.mem.Allocator, id: u64, result: JsonValue): !JsonValue;
export fn errorResponseValue(allocator: std.mem.Allocator, id: u64?, code: BidiErrorCode, message: &[]u8): !JsonValue;
export fn errorResponseValueWithStack(allocator: std.mem.Allocator, id: u64?, code: BidiErrorCode, message: &[]u8, stacktrace: &[]u8): !JsonValue;
export fn eventMessageValue(allocator: std.mem.Allocator, method: &[]u8, params: JsonValue): !JsonValue;
export fn encodeCommandJson(allocator: std.mem.Allocator, cmd: BidiCommand): ![]u8;
export fn encodeSuccessResponseJson(allocator: std.mem.Allocator, id: u64, result: JsonValue): ![]u8;
export fn encodeErrorResponseJson(allocator: std.mem.Allocator, id: u64?, code: BidiErrorCode, message: &[]u8): ![]u8;
export fn encodeEventJson(allocator: std.mem.Allocator, method: &[]u8, params: JsonValue): ![]u8;
export fn encodeJsonValue(allocator: std.mem.Allocator, val: JsonValue): ![]u8;
export enum RemoteValueType {
    Undefined,
    Null,
    String,
    Number,
    Boolean,
    BigInt,
    Symbol,
    Array,
    Object,
    Function,
    RegExp,
    Date,
    Map,
    Set,
    WeakMap,
    WeakSet,
    Generator,
    Error,
    Proxy,
    Promise,
    TypedArray,
    ArrayBuffer,
    NodeList,
    HtmlCollection,
    Node,
    Window
}

export class BidiRemoteValue {
    kind: RemoteValueType,
    bool_val: bool,
    num_val: f64,
    special_number: (&[]u8)?,
    str_val: &[]u8,
    regexp_pattern: &[]u8,
    regexp_flags: (&[]u8)?,
    handle: (&[]u8)?,
    internal_id: (&[]u8)?,
    shared_id: (&[]u8)?,
    window_context: (&[]u8)?,
    raw_value: JsonValue?,
}

export class RemoteValueResult {
    ok: bool,
    value: BidiRemoteValue,
    err: BidiError,
}

export class ValidationResult {
    ok: bool,
    err: BidiError,
}

export fn isSpecialNumber(s: &[]u8): bool;
export fn isValidBigIntString(s: &[]u8): bool;
export fn encodeRemoteValueFromJson(allocator: std.mem.Allocator, val: JsonValue, handle: (&[]u8)?): !JsonValue;
export fn encodeRemoteValue(allocator: std.mem.Allocator, rv: BidiRemoteValue): !JsonValue;
export fn decodeRemoteValue(val: JsonValue): RemoteValueResult;
export fn validateLocalOrRemoteArgument(val: JsonValue, depth: usize): ValidationResult;
export fn normalizeDeepSerializedValue(allocator: std.mem.Allocator, val: JsonValue): !JsonValue;
export class BidiStackFrame {
    column_number: u64,
    function_name: &[]u8,
    line_number: u64,
    url: &[]u8,
}

export class BidiStackTrace {
    call_frames: &[]BidiStackFrame,
}

export fn encodeStackTrace(allocator: std.mem.Allocator, trace: BidiStackTrace): !JsonValue;
export fn isValidRealmType(t: &[]u8): bool;
export class BidiRealmInfo {
    realm: &[]u8,
    origin: &[]u8,
    realm_type: &[]u8,
    context: (&[]u8)?,
    sandbox: (&[]u8)?,
}

export fn encodeRealmInfo(allocator: std.mem.Allocator, info: BidiRealmInfo): !JsonValue;
export class SessionStatusResult {
    ready: bool,
    message: &[]u8,
}

export class SessionSubscribeParams {
    events: []&[]u8,
    contexts: []&[]u8,
    user_contexts: []&[]u8,
}

export class SessionSubscribeParseResult {
    ok: bool,
    params: SessionSubscribeParams,
    err: BidiError,
}

export class SessionUnsubscribeParams {
    by_subscriptions: bool,
    subscriptions: []&[]u8,
    events: []&[]u8,
}

export class SessionUnsubscribeParseResult {
    ok: bool,
    params: SessionUnsubscribeParams,
    err: BidiError,
}

export fn parseSessionSubscribeParams(allocator: std.mem.Allocator, params: JsonValue): !SessionSubscribeParseResult;
export fn parseSessionUnsubscribeParams(allocator: std.mem.Allocator, params: JsonValue): !SessionUnsubscribeParseResult;
export enum ReadinessState {
    None,
    Interactive,
    Complete
}

export enum CreateContextType {
    Tab,
    Window
}

export class BrowsingContextInfo {
    context: &[]u8,
    url: &[]u8,
    client_window: &[]u8,
    original_opener: (&[]u8)?,
    parent: (&[]u8)?,
    include_parent: bool,
    user_context: &[]u8,
    children: []JsonValue,
    children_null: bool,
}

export fn encodeBrowsingContextInfo(allocator: std.mem.Allocator, info: BrowsingContextInfo): !JsonValue;
export class GetTreeParams {
    max_depth: u64?,
    root: (&[]u8)?,
}

export class CreateContextParams {
    create_type: CreateContextType,
    reference_context: (&[]u8)?,
    background: bool,
    user_context: (&[]u8)?,
}

export class NavigateParams {
    context: &[]u8,
    url: &[]u8,
    wait: ReadinessState,
}

export class ReloadParams {
    context: &[]u8,
    ignore_cache: bool?,
    wait: ReadinessState,
}

export class CloseContextParams {
    context: &[]u8,
    prompt_unload: bool,
}

export class ActivateContextParams {
    context: &[]u8,
}

export class TraverseHistoryParams {
    context: &[]u8,
    delta: i64,
}

export class ViewportSize {
    width: u64,
    height: u64,
}

export class SetViewportParams {
    context: (&[]u8)?,
    viewport: ViewportSize?,
    viewport_explicit_null: bool,
    device_pixel_ratio: f64?,
    user_contexts: []&[]u8,
}

export class CaptureScreenshotParams {
    context: &[]u8,
    origin: &[]u8,
    format_type: (&[]u8)?,
    format_quality: f64?,
}

export class PrintParams {
    context: &[]u8,
    background: bool,
    landscape: bool,
    scale: f64,
    shrink_to_fit: bool,
}

export class LocateNodesParams {
    context: &[]u8,
    locator_type: &[]u8,
    locator_value: &[]u8,
    max_node_count: u64?,
    serialization_max_dom_depth: u64?,
}

export class BrowsingContextValidation {
    ok: bool,
    err: BidiError,
}

export fn validateGetTreeParams(params: JsonValue): BrowsingContextValidation;
export fn validateCreateContextParams(params: JsonValue): BrowsingContextValidation;
export fn validateNavigateParams(params: JsonValue): BrowsingContextValidation;
export fn validateReloadParams(params: JsonValue): BrowsingContextValidation;
export fn validateCloseContextParams(params: JsonValue): BrowsingContextValidation;
export fn validateActivateContextParams(params: JsonValue): BrowsingContextValidation;
export fn validateTraverseHistoryParams(params: JsonValue): BrowsingContextValidation;
export fn validateSetViewportParams(params: JsonValue): BrowsingContextValidation;
export fn validateCaptureScreenshotParams(params: JsonValue): BrowsingContextValidation;
export fn validatePrintParams(params: JsonValue): BrowsingContextValidation;
export fn validateLocateNodesParams(params: JsonValue): BrowsingContextValidation;
export fn buildBrowsingContextCreatedEvent(allocator: std.mem.Allocator, info: BrowsingContextInfo): !JsonValue;
export fn buildBrowsingContextDestroyedEvent(allocator: std.mem.Allocator, info: BrowsingContextInfo): !JsonValue;
export fn buildBrowsingContextNavigationEvent(allocator: std.mem.Allocator, method: &[]u8, context: &[]u8, navigation: (&[]u8)?, url: &[]u8, timestamp_ms: u64): !JsonValue;
export fn validateInputPerformActionsParams(params: JsonValue): BrowsingContextValidation;
export fn validateInputReleaseActionsParams(params: JsonValue): BrowsingContextValidation;
export fn validateInputSetFilesParams(params: JsonValue): BrowsingContextValidation;
export enum BidiLogLevel {
    Debug,
    Info,
    Warn,
    Error
}

export class BidiLogSource {
    realm: &[]u8,
    context: (&[]u8)?,
}

export class BidiConsoleLogEntry {
    level: BidiLogLevel,
    source: BidiLogSource,
    text: (&[]u8)?,
    timestamp: u64,
    method: &[]u8,
    args: []JsonValue,
    stack_trace: BidiStackTrace?,
}

export class BidiJavascriptLogEntry {
    level: BidiLogLevel,
    source: BidiLogSource,
    text: (&[]u8)?,
    timestamp: u64,
    stack_trace: BidiStackTrace?,
}

export fn buildConsoleLogEntryEvent(allocator: std.mem.Allocator, entry: BidiConsoleLogEntry): !JsonValue;
export fn buildJavascriptLogEntryEvent(allocator: std.mem.Allocator, entry: BidiJavascriptLogEntry): !JsonValue;
export fn validateScriptTarget(target_opt: JsonValue?): BrowsingContextValidation;
export fn validateResultOwnership(val_opt: JsonValue?): BrowsingContextValidation;
export fn validateScriptEvaluateParams(params: JsonValue): BrowsingContextValidation;
export fn validateScriptCallFunctionParams(params: JsonValue): BrowsingContextValidation;
export fn validateScriptDisownParams(allocator: std.mem.Allocator, params: JsonValue): !BrowsingContextValidation;
export fn validateScriptAddPreloadParams(allocator: std.mem.Allocator, params: JsonValue): !BrowsingContextValidation;
export fn validateScriptRemovePreloadParams(params: JsonValue): BrowsingContextValidation;
export fn validateScriptGetRealmsParams(params: JsonValue): BrowsingContextValidation;
export fn buildScriptMessageEvent(allocator: std.mem.Allocator, channel: &[]u8, data: JsonValue, realm: &[]u8, context: (&[]u8)?): !JsonValue;
export fn buildScriptRealmCreatedEvent(allocator: std.mem.Allocator, info: BidiRealmInfo): !JsonValue;
export fn buildScriptRealmDestroyedEvent(allocator: std.mem.Allocator, realm: &[]u8): !JsonValue;
export fn isValidInterceptPhase(phase: &[]u8): bool;
export fn validateNetworkHeaders(val_opt: JsonValue?): BrowsingContextValidation;
export fn validateNetworkAddInterceptParams(allocator: std.mem.Allocator, params: JsonValue): !BrowsingContextValidation;
export fn validateNetworkRemoveInterceptParams(params: JsonValue): BrowsingContextValidation;
export fn validateNetworkContinueRequestParams(params: JsonValue): BrowsingContextValidation;
export fn validateNetworkContinueResponseParams(params: JsonValue): BrowsingContextValidation;
export fn validateNetworkFailRequestParams(params: JsonValue): BrowsingContextValidation;
export fn validateNetworkProvideResponseParams(params: JsonValue): BrowsingContextValidation;
export class BidiNetworkRequestData {
    request: &[]u8,
    url: &[]u8,
    method: &[]u8,
    headers_size: u64,
    body_size: u64,
}

export class BidiNetworkResponseData {
    url: &[]u8,
    protocol: &[]u8,
    status: u64,
    status_text: &[]u8,
    from_cache: bool,
    mime_type: &[]u8,
    bytes_received: u64,
    headers_size: u64,
    body_size: u64,
}

export fn encodeNetworkRequestData(allocator: std.mem.Allocator, req: BidiNetworkRequestData): !JsonValue;
export fn encodeNetworkResponseData(allocator: std.mem.Allocator, resp: BidiNetworkResponseData): !JsonValue;
export fn buildNetworkEvent(allocator: std.mem.Allocator, method: &[]u8, context: (&[]u8)?, is_blocked: bool, navigation: (&[]u8)?, redirect_count: u64, request: BidiNetworkRequestData, response: BidiNetworkResponseData?, error_text: (&[]u8)?, timestamp_ms: u64): !JsonValue;
export enum PartitionDescriptorKind {
    Default,
    Context,
    StorageKey
}

export class BidiPartitionDescriptor {
    kind: PartitionDescriptorKind,
    context: (&[]u8)?,
    user_context: (&[]u8)?,
    source_origin: (&[]u8)?,
    has_cross_site_ancestor: bool?,
}

export class PartitionParseResult {
    ok: bool,
    partition: BidiPartitionDescriptor,
    err: BidiError,
}

export fn isValidSameSite(s: &[]u8): bool;
export fn parsePartitionDescriptor(val_opt: JsonValue?): PartitionParseResult;
export fn validateCookieFilter(val_opt: JsonValue?): BrowsingContextValidation;
export fn validateStorageGetCookiesParams(params: JsonValue): BrowsingContextValidation;
export fn validateStorageDeleteCookiesParams(params: JsonValue): BrowsingContextValidation;
export fn validateStorageSetCookieParams(params: JsonValue): BrowsingContextValidation;
export class BidiCookie {
    name: &[]u8,
    value: BidiBytesValue,
    domain: &[]u8,
    path: &[]u8,
    size: u64,
    http_only: bool,
    secure: bool,
    same_site: &[]u8,
    expiry: u64?,
}

export fn encodeBidiCookie(allocator: std.mem.Allocator, c: BidiCookie): !JsonValue;
export fn encodePartitionKey(allocator: std.mem.Allocator, part: BidiPartitionDescriptor): !JsonValue;
export class BidiFrameRecord {
    context: &[]u8,
    parent: (&[]u8)?,
    top_level_context: &[]u8,
    user_context: &[]u8,
}

export class BidiFrameIndex {
    allocator: std.mem.Allocator,
    records: std.ArrayListUnmanaged(BidiFrameRecord),
    fn init(allocator: std.mem.Allocator): BidiFrameIndex;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn upsert(_: auto, context: &[]u8, parent: (&[]u8)?, top_level_context: &[]u8, user_context: (&[]u8)?): !void;
    fn get(context: &[]u8): BidiFrameRecord?;
    fn contains(context: &[]u8): bool;
    fn topLevelContext(context: &[]u8): &[]u8;
    fn remove(_: auto, context: &[]u8);
}

export class BidiSubscription {
    id: &[]u8,
    events: std.ArrayListUnmanaged([]const u8),
    contexts: std.ArrayListUnmanaged([]const u8),
    user_contexts: std.ArrayListUnmanaged([]const u8),
    channel: (&[]u8)?,
    fn hasEvent(event_name: &[]u8): bool;
    fn hasContext(ctx: &[]u8): bool;
    fn hasUserContext(uctx: &[]u8): bool;
    fn isGlobal(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SubscribeOutcome {
    ok: bool,
    subscription_id: &[]u8,
    err: BidiError,
}

export class UnsubscribeOutcome {
    ok: bool,
    err: BidiError,
}

export class BufferedEventEntry {
    id: u64,
    event: JsonValue,
}

export fn extractEventContext(event: JsonValue): (&[]u8)?;
export fn extractEventUserContext(event: JsonValue, frame_index: BidiFrameIndex): (&[]u8)?;
export class BidiSubscriptionManager {
    allocator: std.mem.Allocator,
    next_subscription_number: u64,
    subscriptions: std.ArrayListUnmanaged(BidiSubscription),
    next_buffer_id: u64,
    buffer_capacity: usize,
    buffered_events: std.ArrayListUnmanaged(BufferedEventEntry),
    sent_markers: std.ArrayListUnmanaged(SentChannelMarker),
    fn init(allocator: std.mem.Allocator): BidiSubscriptionManager;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn count(): usize;
    fn nextSubscriptionId(_: auto): ![]u8;
    fn subscribe(_: auto, events: &[]&[]u8, contexts: &[]&[]u8, user_contexts: &[]&[]u8, channel: (&[]u8)?): !SubscribeOutcome;
    fn unsubscribeByIds(_: auto, ids: &[]&[]u8): UnsubscribeOutcome;
    fn unsubscribeByEvents(_: auto, events: &[]&[]u8, channel: (&[]u8)?): !UnsubscribeOutcome;
    fn contextMatches(event_ctx: &[]u8, sub: BidiSubscription, frame_index: BidiFrameIndex): bool;
    fn subscriptionMatchesEvent(sub: BidiSubscription, event: JsonValue, frame_index: BidiFrameIndex): bool;
    fn isSubscribed(event: JsonValue, frame_index: BidiFrameIndex): bool;
    fn routeEvent(allocator: std.mem.Allocator, event: JsonValue, frame_index: BidiFrameIndex): ![]JsonValue;
    fn bufferEvent(_: auto, event: JsonValue): !u64;
    fn isNewForChannel(entry: BufferedEventEntry, channel: (&[]u8)?): bool;
    fn markBufferedEventSent(_: auto, event_id: u64, channel: (&[]u8)?): !void;
    fn replayBufferedEvents(_: auto, allocator: std.mem.Allocator, frame_index: BidiFrameIndex): ![]JsonValue;
}

export class BidiSessionRegistry {
    allocator: std.mem.Allocator,
    next_session_number: u64,
    active_sessions: std.ArrayListUnmanaged([]const u8),
    fn init(allocator: std.mem.Allocator): BidiSessionRegistry;
    fn deinit(_: auto);
    fn activeCount(): usize;
    fn contains(session_id: &[]u8): bool;
    fn registerSession(_: auto, session_id: &[]u8): !bool;
    fn createSession(_: auto): !&[]u8;
    fn releaseSession(_: auto, session_id: &[]u8);
}

export enum BidiDispatchTarget {
    HandledLocally,
    AutomationBackend,
    InputBackend,
    Error
}

export class BidiCommandOutcome {
    response: JsonValue,
    session_id: (&[]u8)?,
    channel: (&[]u8)?,
    close_connection: bool,
    target: BidiDispatchTarget,
    domain: BidiDomain,
    method: &[]u8,
    command_id: u64,
}

export class BidiUnhandledPromptBehavior {
    default_handler: &[]u8,
    alert: (&[]u8)?,
    before_unload: (&[]u8)?,
    confirm: (&[]u8)?,
    file: (&[]u8)?,
    prompt: (&[]u8)?,
    fn handlerFor(prompt_type: &[]u8): &[]u8;
}

export fn validateDomainCommandParams(allocator: std.mem.Allocator, method: &[]u8, params: JsonValue): !BrowsingContextValidation;
export class BidiConnectionState {
    allocator: std.mem.Allocator,
    session_id: (&[]u8)?,
    web_socket_url: (&[]u8)?,
    subscriptions: BidiSubscriptionManager,
    frame_index: BidiFrameIndex,
    known_user_contexts: std.ArrayListUnmanaged([]const u8),
    unhandled_prompt_behavior: BidiUnhandledPromptBehavior,
    fn init(allocator: std.mem.Allocator): !BidiConnectionState;
    fn initWithWebSocketUrl(allocator: std.mem.Allocator, ws_url: &[]u8): !BidiConnectionState;
    fn deinit(_: auto);
    fn sessionId(): (&[]u8)?;
    fn recordKnownContext(_: auto, context: &[]u8, parent: (&[]u8)?, top_level_context: &[]u8, user_context: (&[]u8)?): !void;
    fn recordKnownUserContext(_: auto, user_context: &[]u8): !void;
    fn isKnownUserContext(user_context: &[]u8): bool;
    fn releaseSession(_: auto, registry: &mut BidiSessionRegistry): !void;
    fn handleRawJson(_: auto, raw: &[]u8, registry: &mut BidiSessionRegistry): !BidiCommandOutcome;
    fn handleValue(_: auto, val: JsonValue, registry: &mut BidiSessionRegistry): !BidiCommandOutcome;
    fn dispatchCommand(_: auto, cmd: BidiCommand, registry: &mut BidiSessionRegistry): !BidiCommandOutcome;
    fn handleSessionNew(_: auto, id: u64, params: JsonValue, registry: &mut BidiSessionRegistry): !JsonValue;
    fn handleSessionSubscribe(_: auto, id: u64, params: JsonValue, channel: (&[]u8)?): !JsonValue;
    fn handleSessionUnsubscribe(_: auto, id: u64, params: JsonValue, channel: (&[]u8)?): !JsonValue;
    fn routeEvent(event: JsonValue): ![]JsonValue;
}

export error BidiError { InvalidFrame, InvalidJson, MissingId, MissingMethod, ProtocolError, ConnectionClosed, SessionClosed, ContextClosed, UserContextNotFound, InterceptNotFound, Timeout, InvalidArgument, BufferTooSmall, OutOfMemory, UnsupportedOperation }

export enum BidiMessageType {
    Command,
    Success,
    Error,
    Event
}

export class BidiCommand {
    id: i64,
    method: &[]u8,
    params_json: &[]u8,
}

export class BidiSuccessResponse {
    id: i64,
    result_json: &[]u8,
}

export class BidiErrorResponse {
    id: i64,
    has_id: bool,
    error_code: &[]u8,
    message: &[]u8,
    stacktrace: &[]u8,
}

export class BidiEvent {
    method: &[]u8,
    params_json: &[]u8,
}

export class BidiMessage {
    msg_type: BidiMessageType,
    id: i64,
    has_id: bool,
    method: &[]u8,
    params_json: &[]u8,
    result_json: &[]u8,
    error_code: &[]u8,
    error_message: &[]u8,
    stacktrace: &[]u8,
    fn isSuccess(): bool;
    fn isError(): bool;
    fn isEvent(): bool;
    fn isResponse(): bool;
    fn isCdpEvent(): bool;
    fn toSuccessResponse(): BidiSuccessResponse;
    fn toErrorResponse(): BidiErrorResponse;
    fn toEvent(): BidiEvent;
}

export enum ProxyType {
    Direct,
    Manual,
    Pac,
    Autodetect,
    System
}

export fn proxyTypeName(pt: ProxyType): &[]u8;
export class ProxyConfiguration {
    proxy_type: ProxyType,
    http_proxy: &[]u8,
    ssl_proxy: &[]u8,
    socks_proxy: &[]u8,
    socks_version: u8,
    proxy_autoconfig_url: &[]u8,
    no_proxy: &[]&[]u8,
}

export class SessionCapabilitiesRequest {
    accept_insecure_certs: bool,
    browser_name: &[]u8,
    browser_version: &[]u8,
    platform_name: &[]u8,
    unhandled_prompt_behavior: &[]u8,
    web_socket_url: bool,
}

export class SessionCapabilities {
    accept_insecure_certs: bool,
    browser_name: &[]u8,
    browser_version: &[]u8,
    platform_name: &[]u8,
    user_agent: &[]u8,
    set_window_rect: bool,
}

export class SessionNewResult {
    session_id: &[]u8,
    capabilities: SessionCapabilities,
}

export class SessionStatusResult {
    ready: bool,
    message: &[]u8,
}

export class SessionSubscribeParams {
    events: &[]&[]u8,
    contexts: &[]&[]u8,
    user_contexts: &[]&[]u8,
}

export class SessionUnsubscribeParams {
    events: &[]&[]u8,
    contexts: &[]&[]u8,
    subscriptions: &[]&[]u8,
}

export enum ClientWindowState {
    Fullscreen,
    Maximized,
    Minimized,
    Normal
}

export class ClientWindowInfo {
    client_window: &[]u8,
    active: bool,
    state: ClientWindowState,
    x: i32,
    y: i32,
    width: u32,
    height: u32,
}

export class UserContextInfo {
    user_context: &[]u8,
}

export class CreateUserContextParams {
    accept_insecure_certs: bool,
    has_proxy: bool,
    proxy: ProxyConfiguration,
}

export enum DownloadBehaviorPolicy {
    Allowed,
    Denied,
    Default
}

export class DownloadBehaviorParams {
    policy: DownloadBehaviorPolicy,
    destination_folder: &[]u8,
    user_contexts: &[]&[]u8,
}

export enum CreateContextType {
    Tab,
    Window
}

export fn createContextTypeName(ct: CreateContextType): &[]u8;
export enum ReadinessState {
    None,
    Interactive,
    Complete
}

export fn readinessStateName(rs: ReadinessState): &[]u8;
export enum UserPromptType {
    Alert,
    Confirm,
    Prompt,
    BeforeUnload
}

export fn userPromptTypeName(pt: UserPromptType): &[]u8;
export fn parseUserPromptType(raw: &[]u8): UserPromptType;
export class BrowsingContextInfo {
    context: &[]u8,
    url: &[]u8,
    parent: &[]u8,
    user_context: &[]u8,
    original_opener: &[]u8,
    client_window: &[]u8,
}

export class BidiNavigationInfo {
    context: &[]u8,
    navigation: &[]u8,
    timestamp: i64,
    url: &[]u8,
}

export class CreateContextParams {
    context_type: CreateContextType,
    reference_context: &[]u8,
    background: bool,
    user_context: &[]u8,
}

export class NavigateParams {
    context: &[]u8,
    url: &[]u8,
    wait: ReadinessState,
}

export class NavigateResult {
    navigation: &[]u8,
    url: &[]u8,
}

export class ReloadParams {
    context: &[]u8,
    ignore_cache: bool,
    wait: ReadinessState,
}

export enum CaptureScreenshotOrigin {
    Viewport,
    Document
}

export class CaptureScreenshotClip {
    enabled: bool,
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

export class CaptureScreenshotParams {
    context: &[]u8,
    origin: CaptureScreenshotOrigin,
    format_type: &[]u8,
    quality: f64,
    clip: CaptureScreenshotClip,
}

export enum PrintOrientation {
    Portrait,
    Landscape
}

export class PrintMargin {
    top: f64,
    bottom: f64,
    left: f64,
    right: f64,
}

export class PrintPageSize {
    width: f64,
    height: f64,
}

export class PrintParams {
    context: &[]u8,
    background: bool,
    orientation: PrintOrientation,
    scale: f64,
    shrink_to_fit: bool,
    margin: PrintMargin,
    page: PrintPageSize,
}

export class SetViewportParams {
    context: &[]u8,
    width: u32,
    height: u32,
    device_pixel_ratio: f64,
    reset_viewport: bool,
}

export enum LocatorType {
    Css,
    XPath,
    InnerText,
    Accessibility,
    Context
}

export fn locatorTypeName(lt: LocatorType): &[]u8;
export class BidiLocator {
    locator_type: LocatorType,
    value: &[]u8,
    ignore_case: bool,
    match_type: &[]u8,
    role: &[]u8,
    name: &[]u8,
}

export class LocateNodesParams {
    context: &[]u8,
    locator: BidiLocator,
    max_node_count: u32,
    sandbox: &[]u8,
}

export class HandleUserPromptParams {
    context: &[]u8,
    accept: bool,
    user_text: &[]u8,
    has_user_text: bool,
}

export class UserPromptOpenedEvent {
    context: &[]u8,
    prompt_type: UserPromptType,
    message: &[]u8,
    default_value: &[]u8,
}

export enum RealmType {
    Window,
    DedicatedWorker,
    SharedWorker,
    ServiceWorker,
    Worker,
    PaintWorklet,
    AudioWorklet,
    Worklet
}

export fn realmTypeName(rt: RealmType): &[]u8;
export fn parseRealmType(raw: &[]u8): RealmType;
export enum ResultOwnership {
    None,
    Root
}

export fn resultOwnershipName(ro: ResultOwnership): &[]u8;
export class ScriptTarget {
    context: &[]u8,
    sandbox: &[]u8,
    realm: &[]u8,
}

export class SerializationOptions {
    max_dom_depth: i32,
    max_object_depth: i32,
    include_shadow_tree: &[]u8,
}

export enum EvaluateResultKind {
    Success,
    Exception
}

export class BidiRemoteValue {
    value_type: &[]u8,
    value_raw: &[]u8,
    handle: &[]u8,
    shared_id: &[]u8,
}

export class BidiExceptionDetails {
    text: &[]u8,
    line_number: i64,
    column_number: i64,
}

export class EvaluateParams {
    expression: &[]u8,
    target: ScriptTarget,
    await_promise: bool,
    result_ownership: ResultOwnership,
    user_activation: bool,
}

export class CallFunctionParams {
    function_declaration: &[]u8,
    target: ScriptTarget,
    arguments_json: &[]u8,
    this_json: &[]u8,
    await_promise: bool,
    result_ownership: ResultOwnership,
    user_activation: bool,
}

export class EvaluateResult {
    kind: EvaluateResultKind,
    realm: &[]u8,
    result: BidiRemoteValue,
    exception: BidiExceptionDetails,
}

export class AddPreloadScriptParams {
    function_declaration: &[]u8,
    contexts: &[]&[]u8,
    user_contexts: &[]&[]u8,
    sandbox: &[]u8,
}

export class DisownParams {
    handles: &[]&[]u8,
    target: ScriptTarget,
}

export class RealmInfo {
    realm: &[]u8,
    origin: &[]u8,
    realm_type: RealmType,
    context: &[]u8,
    sandbox: &[]u8,
}

export enum InterceptPhase {
    BeforeRequestSent,
    ResponseStarted,
    AuthRequired
}

export fn interceptPhaseName(phase: InterceptPhase): &[]u8;
export enum BytesValueType {
    String,
    Base64
}

export class BytesValue {
    value_type: BytesValueType,
    value: &[]u8,
}

export class BidiHeader {
    name: &[]u8,
    value: &[]u8,
}

export class BidiCookie {
    name: &[]u8,
    value: &[]u8,
    domain: &[]u8,
    path: &[]u8,
    size: u64,
    http_only: bool,
    secure: bool,
    same_site: &[]u8,
    expiry: i64,
}

export enum UrlPatternType {
    String,
    Pattern
}

export class UrlPattern {
    pattern_type: UrlPatternType,
    pattern: &[]u8,
    protocol: &[]u8,
    hostname: &[]u8,
    port: &[]u8,
    pathname: &[]u8,
    search: &[]u8,
}

export class AddInterceptParams {
    phases: &[]InterceptPhase,
    contexts: &[]&[]u8,
    url_patterns: &[]UrlPattern,
}

export class ContinueRequestParams {
    request: &[]u8,
    url: &[]u8,
    method: &[]u8,
    body: &[]u8,
    headers: &[]BidiHeader,
}

export class ProvideResponseParams {
    request: &[]u8,
    status_code: u16,
    reason_phrase: &[]u8,
    body: &[]u8,
    body_base64: bool,
    headers: &[]BidiHeader,
}

export class ContinueResponseParams {
    request: &[]u8,
    status_code: u16,
    reason_phrase: &[]u8,
    headers: &[]BidiHeader,
}

export enum AuthAction {
    ProvideCredentials,
    Default,
    Cancel
}

export class ContinueWithAuthParams {
    request: &[]u8,
    action: AuthAction,
    username: &[]u8,
    password: &[]u8,
}

export enum CacheBehavior {
    Default,
    Bypass
}

export enum InputSourceType {
    None,
    Key,
    Pointer,
    Wheel
}

export enum BidiPointerType {
    Mouse,
    Pen,
    Touch
}

export enum BidiMouseButton {
    Left,
    Middle,
    Right,
    Back,
    Forward
}

export fn bidiMouseButtonCode(btn: BidiMouseButton): u8;
export class SetFilesParams {
    context: &[]u8,
    element_shared_id: &[]u8,
    files: &[]&[]u8,
}

export enum PartitionKind {
    Context,
    StorageKey
}

export class PartitionDescriptor {
    kind: PartitionKind,
    context: &[]u8,
    user_context: &[]u8,
    source_origin: &[]u8,
}

export enum LogLevel {
    Debug,
    Info,
    Warn,
    Error
}

export fn parseLogLevel(raw: &[]u8): LogLevel;
export class LogEntry {
    level: LogLevel,
    entry_type: &[]u8,
    method: &[]u8,
    text: &[]u8,
    timestamp: i64,
    context: &[]u8,
    realm: &[]u8,
}

export enum NetworkConditionType {
    Online,
    Offline
}

export class EmulationUserAgentParams {
    user_agent: &[]u8,
    contexts: &[]&[]u8,
    user_contexts: &[]&[]u8,
}

export class EmulationLocaleParams {
    locale: &[]u8,
    contexts: &[]&[]u8,
    user_contexts: &[]&[]u8,
}

export fn bidiWriteJsonEscaped(buf: []u8, pos: usize, s: &[]u8): usize ! BidiError;
export fn bidiWriteStr(buf: []u8, pos: usize, s: &[]u8): usize ! BidiError;
export enum BidiConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Closed
}

export class BidiPendingCall {
    id: i64,
    method: &[]u8,
    completed: bool,
    is_error: bool,
    result_json: &[]u8,
    error_code: &[]u8,
    error_message: &[]u8,
    stacktrace: &[]u8,
}

export class BidiEventListener {
    method_filter: &[]u8,
    callback: BidiEventCallback,
    ctx: usize,
    once: bool,
    active: bool,
}

export class BidiPipeTarget {
    callback: BidiPipeEmitterFn,
    ctx: usize,
}

export class BidiFrameScanner {
    fn indexOfByte(input: &[]u8, needle: u8): usize?;
    fn indexOfBidiDelimiter(input: &[]u8): usize?;
    fn extractField(json_obj: &[]u8, key: &[]u8, unquote: bool): (&[]u8)?;
    fn parseI64(raw: &[]u8): i64?;
    fn decodeMessage(raw: &[]u8): BidiMessage ! BidiError;
    fn encodeCommand(cmd: BidiCommand, buf: []u8): usize ! BidiError;
    fn encodeCommandAlloc(alloc: std.mem.Allocator, cmd: BidiCommand): []u8 ! BidiError;
}

export class BidiConnection {
    allocator: std.mem.Allocator,
    url: &[]u8,
    state: BidiConnectionState,
    next_id: i64,
    timeout_ms: u32,
    delay_ms: u32,
    pending: std.AutoHashMapUnmanaged(i64, BidiPendingCall),
    listeners: std.ArrayList(BidiEventListener),
    pipes: std.ArrayList(BidiPipeTarget),
    owned_strings: std.ArrayList([]u8),
    transport_fn: BidiSendTransportFn?,
    transport_ctx: usize,
    native_ws: (&mut CdpNativeWsTransport)?,
    total_sent: u64,
    total_received: u64,
    total_events: u64,
    fn init(alloc: std.mem.Allocator, ws_url: &[]u8): BidiConnection;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BidiConnection);
    fn intern(_: auto, s: &[]u8): &[]u8 ! BidiError;
    fn closed(): bool;
    fn setTransport(_: auto, cb: BidiSendTransportFn, ctx: usize);
    fn attachNativeWsTransport(_: auto, ws: &mut CdpNativeWsTransport);
    fn markConnected(_: auto);
    fn unbind(_: auto);
    fn close(_: auto);
    fn allocateId(_: auto): i64;
    fn on(_: auto, method_filter: &[]u8, callback: BidiEventCallback, ctx: usize): void ! BidiError;
    fn once(_: auto, method_filter: &[]u8, callback: BidiEventCallback, ctx: usize): void ! BidiError;
    fn pipeTo(_: auto, callback: BidiPipeEmitterFn, ctx: usize): void ! BidiError;
    fn sendCommand(_: auto, method: &[]u8, params_json: &[]u8, out_buf: []u8): i64 ! BidiError;
    fn sendAndTake(_: auto, method: &[]u8, params_json: &[]u8, out_buf: []u8): BidiSuccessResponse ! BidiError;
    fn onMessage(_: auto, raw_frame: &[]u8): BidiMessage ! BidiError;
    fn takePending(_: auto, id: i64): BidiPendingCall?;
    fn pendingCount(): usize;
    fn matchesFilter(filter: &[]u8, method: &[]u8): bool;
    fn dispatchEvent(_: auto, ev: BidiEvent);
}

export class BidiSession {
    conn: &mut BidiConnection,
    session_id_buf: [128]u8,
    session_id_len: usize,
    browser_name_buf: [64]u8,
    browser_name_len: usize,
    browser_version_buf: [64]u8,
    browser_version_len: usize,
    user_agent_buf: [256]u8,
    user_agent_len: usize,
    accept_insecure_certs: bool,
    ended: bool,
    fn init(conn: &mut BidiConnection): BidiSession;
    fn id(): &[]u8;
    fn browserName(): &[]u8;
    fn browserVersion(): &[]u8;
    fn userAgent(): &[]u8;
    fn capabilities(): SessionCapabilities;
    fn start(_: auto, req: SessionCapabilitiesRequest): void ! BidiError;
    fn status(_: auto): SessionStatusResult ! BidiError;
    fn subscribe(_: auto, events: &[]&[]u8, contexts: &[]&[]u8): void ! BidiError;
    fn unsubscribe(_: auto, events: &[]&[]u8): void ! BidiError;
    fn sendCommand(_: auto, method: &[]u8, params_json: &[]u8, out_buf: []u8): BidiSuccessResponse ! BidiError;
    fn end(_: auto): void ! BidiError;
}

export class BidiUserContext {
    session: &mut BidiSession,
    id_buf: [128]u8,
    id_len: usize,
    closed: bool,
    fn init(session: &mut BidiSession, user_context_id: &[]u8): BidiUserContext;
    fn id(): &[]u8;
    fn isDefault(): bool;
    fn createBrowsingContext(_: auto, ctx_type: CreateContextType, background: bool, id_out_buf: []u8): &[]u8 ! BidiError;
    fn remove(_: auto): void ! BidiError;
    fn getCookiesRaw(_: auto): &[]u8 ! BidiError;
    fn setPermission(_: auto, name: &[]u8, state: &[]u8, origin: &[]u8): void ! BidiError;
}

export class BidiBrowser {
    allocator: std.mem.Allocator,
    session: &mut BidiSession,
    user_contexts: std.ArrayList([]u8),
    closed: bool,
    fn init(alloc: std.mem.Allocator, session: &mut BidiSession): BidiBrowser;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BidiBrowser);
    fn recordUserContext(_: auto, uc_id: &[]u8): void ! BidiError;
    fn forgetUserContext(_: auto, uc_id: &[]u8);
    fn userContextCount(): usize;
    fn hasUserContext(uc_id: &[]u8): bool;
    fn getUserContexts(_: auto): usize ! BidiError;
    fn createUserContext(_: auto, params: CreateUserContextParams): BidiUserContext ! BidiError;
    fn removeUserContext(_: auto, uc_id: &[]u8): void ! BidiError;
    fn setDownloadBehavior(_: auto, params: DownloadBehaviorParams): void ! BidiError;
    fn close(_: auto): void ! BidiError;
}

export enum BidiNavigationState {
    Pending,
    Started,
    Committed,
    DomContentLoaded,
    Loaded,
    FragmentNavigated,
    Failed,
    Aborted
}

export class BidiNavigation {
    navigation_id_buf: [128]u8,
    navigation_id_len: usize,
    context_id_buf: [128]u8,
    context_id_len: usize,
    url_buf: [512]u8,
    url_len: usize,
    state: BidiNavigationState,
    timestamp: i64,
    fn init(context_id: &[]u8, navigation_id: &[]u8, nav_url: &[]u8): BidiNavigation;
    fn id(): &[]u8;
    fn contextId(): &[]u8;
    fn url(): &[]u8;
    fn setContextId(_: auto, s: &[]u8);
    fn setNavigationId(_: auto, s: &[]u8);
    fn setUrl(_: auto, s: &[]u8);
    fn applyEvent(_: auto, event_method: &[]u8, params_json: &[]u8);
}

export class BidiDialog {
    session: &mut BidiSession,
    context_id_buf: [128]u8,
    context_id_len: usize,
    message_buf: [512]u8,
    message_len: usize,
    prompt_type: UserPromptType,
    handled: bool,
    fn init(session: &mut BidiSession, context_id: &[]u8, prompt_type: UserPromptType, prompt_msg: &[]u8): BidiDialog;
    fn message(): &[]u8;
    fn accept(_: auto, user_text: &[]u8): void ! BidiError;
    fn dismiss(_: auto): void ! BidiError;
}

export class BidiRealm {
    session: &mut BidiSession,
    realm_id_buf: [128]u8,
    realm_id_len: usize,
    context_id_buf: [128]u8,
    context_id_len: usize,
    origin_buf: [256]u8,
    origin_len: usize,
    sandbox_buf: [128]u8,
    sandbox_len: usize,
    realm_type: RealmType,
    disposed: bool,
    fn init(session: &mut BidiSession, context_id: &[]u8, realm_id: &[]u8, realm_origin: &[]u8, realm_sandbox: &[]u8, realm_type: RealmType): BidiRealm;
    fn id(): &[]u8;
    fn contextId(): &[]u8;
    fn origin(): &[]u8;
    fn sandbox(): &[]u8;
    fn writeTargetJson(buf: []u8, pos: usize): usize ! BidiError;
    fn parseEvaluateResult(result_json: &[]u8): EvaluateResult;
    fn evaluate(_: auto, expression: &[]u8, await_promise: bool, ownership: ResultOwnership): EvaluateResult ! BidiError;
    fn callFunction(_: auto, function_declaration: &[]u8, arguments_json: &[]u8, await_promise: bool, ownership: ResultOwnership): EvaluateResult ! BidiError;
    fn disown(_: auto, handles: &[]&[]u8): void ! BidiError;
}

export class BidiBrowsingContext {
    session: &mut BidiSession,
    id_buf: [128]u8,
    id_len: usize,
    parent_id_buf: [128]u8,
    parent_id_len: usize,
    user_context_buf: [128]u8,
    user_context_len: usize,
    url_buf: [512]u8,
    url_len: usize,
    closed: bool,
    fn init(session: &mut BidiSession, context_id: &[]u8, user_context: &[]u8, parent_id: &[]u8, initial_url: &[]u8): BidiBrowsingContext;
    fn create(session: &mut BidiSession, ctx_type: CreateContextType, user_context: &[]u8, background: bool): BidiBrowsingContext ! BidiError;
    fn id(): &[]u8;
    fn parentId(): &[]u8;
    fn userContextId(): &[]u8;
    fn url(): &[]u8;
    fn setUrl(_: auto, new_url: &[]u8);
    fn defaultRealm(): BidiRealm;
    fn sandboxRealm(sandbox_name: &[]u8): BidiRealm;
    fn navigate(_: auto, target_url: &[]u8, wait: ReadinessState): BidiNavigation ! BidiError;
    fn reload(_: auto, ignore_cache: bool, wait: ReadinessState): NavigateResult ! BidiError;
    fn activate(_: auto): void ! BidiError;
    fn traverseHistory(_: auto, delta: i32): void ! BidiError;
    fn captureScreenshot(_: auto, params: CaptureScreenshotParams): &[]u8 ! BidiError;
    fn print(_: auto, params: PrintParams): &[]u8 ! BidiError;
    fn setViewport(_: auto, params: SetViewportParams): void ! BidiError;
    fn locateNodes(_: auto, locator: BidiLocator, max_node_count: u32): &[]u8 ! BidiError;
    fn handleUserPrompt(_: auto, accept: bool, user_text: &[]u8): void ! BidiError;
    fn evaluate(_: auto, expression: &[]u8, await_promise: bool): EvaluateResult ! BidiError;
    fn callFunction(_: auto, fn_decl: &[]u8, args_json: &[]u8, await_promise: bool): EvaluateResult ! BidiError;
    fn addPreloadScript(_: auto, function_declaration: &[]u8, sandbox: &[]u8): &[]u8 ! BidiError;
    fn disown(_: auto, handles: &[]&[]u8): void ! BidiError;
    fn close(_: auto, prompt_unload: bool): void ! BidiError;
}

export class BidiFrame {
    context: &mut BidiBrowsingContext,
    name_buf: [128]u8,
    name_len: usize,
    fn init(ctx: &mut BidiBrowsingContext, frame_name: &[]u8): BidiFrame;
    fn id(): &[]u8;
    fn url(): &[]u8;
    fn name(): &[]u8;
    fn detached(): bool;
    fn goto(_: auto, target_url: &[]u8, wait: ReadinessState): BidiNavigation ! BidiError;
    fn evaluate(_: auto, expression: &[]u8): EvaluateResult ! BidiError;
    fn locateCss(_: auto, selector: &[]u8, max_count: u32): &[]u8 ! BidiError;
}

export class BidiNetworkIntercept {
    allocator: std.mem.Allocator,
    session: &mut BidiSession,
    active_ids: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, session: &mut BidiSession): BidiNetworkIntercept;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BidiNetworkIntercept);
    fn activeCount(): usize;
    fn hasIntercept(intercept_id: &[]u8): bool;
    fn addIntercept(_: auto, phases: &[]InterceptPhase, contexts: &[]&[]u8, url_patterns: &[]UrlPattern): &[]u8 ! BidiError;
    fn removeIntercept(_: auto, intercept_id: &[]u8): void ! BidiError;
}

export class BidiRequest {
    session: &mut BidiSession,
    request_id_buf: [128]u8,
    request_id_len: usize,
    context_id_buf: [128]u8,
    context_id_len: usize,
    navigation_id_buf: [128]u8,
    navigation_id_len: usize,
    url_buf: [512]u8,
    url_len: usize,
    method_buf: [32]u8,
    method_len: usize,
    is_blocked: bool,
    redirect_count: u32,
    handled: bool,
    fn init(session: &mut BidiSession, request_id: &[]u8, context_id: &[]u8, req_url: &[]u8, req_method: &[]u8, is_blocked: bool): BidiRequest;
    fn fromEventJson(session: &mut BidiSession, params_json: &[]u8): BidiRequest ! BidiError;
    fn id(): &[]u8;
    fn contextId(): &[]u8;
    fn url(): &[]u8;
    fn method(): &[]u8;
    fn continueRequest(_: auto, params: ContinueRequestParams): void ! BidiError;
    fn provideResponse(_: auto, params: ProvideResponseParams): void ! BidiError;
    fn failRequest(_: auto): void ! BidiError;
    fn continueWithAuth(_: auto, params: ContinueWithAuthParams): void ! BidiError;
}

export class BidiResponse {
    session: &mut BidiSession,
    request_id_buf: [128]u8,
    request_id_len: usize,
    url_buf: [512]u8,
    url_len: usize,
    status_text_buf: [64]u8,
    status_text_len: usize,
    protocol_buf: [32]u8,
    protocol_len: usize,
    mime_type_buf: [128]u8,
    mime_type_len: usize,
    status: u16,
    from_cache: bool,
    bytes_received: u64,
    fn init(session: &mut BidiSession, request_id: &[]u8, resp_url: &[]u8, status: u16, status_text: &[]u8): BidiResponse;
    fn fromEventJson(session: &mut BidiSession, params_json: &[]u8): BidiResponse ! BidiError;
    fn requestId(): &[]u8;
    fn url(): &[]u8;
    fn statusText(): &[]u8;
    fn ok(): bool;
    fn continueResponse(_: auto, params: ContinueResponseParams): void ! BidiError;
}

export fn getBidiKeyJsonValue(key: &[]u8): &[]u8;
export class BidiKeyboard {
    session: &mut BidiSession,
    context_id_buf: [128]u8,
    context_id_len: usize,
    fn init(session: &mut BidiSession, context_id: &[]u8): BidiKeyboard;
    fn ctxId(): &[]u8;
    fn sendKeyAction(_: auto, action_type: &[]u8, key: &[]u8): void ! BidiError;
    fn down(_: auto, key: &[]u8): void ! BidiError;
    fn up(_: auto, key: &[]u8): void ! BidiError;
    fn press(_: auto, key: &[]u8, delay_ms: u32): void ! BidiError;
    fn typeText(_: auto, text: &[]u8, delay_ms: u32): void ! BidiError;
}

export class BidiMouse {
    session: &mut BidiSession,
    context_id_buf: [128]u8,
    context_id_len: usize,
    x: f64,
    y: f64,
    pressed_buttons: u8,
    fn init(session: &mut BidiSession, context_id: &[]u8): BidiMouse;
    fn ctxId(): &[]u8;
    fn move(_: auto, target_x: f64, target_y: f64, duration_ms: u32): void ! BidiError;
    fn down(_: auto, button: BidiMouseButton): void ! BidiError;
    fn up(_: auto, button: BidiMouseButton): void ! BidiError;
    fn click(_: auto, target_x: f64, target_y: f64, button: BidiMouseButton, count: u32): void ! BidiError;
    fn wheel(_: auto, delta_x: i32, delta_y: i32): void ! BidiError;
}

export class BidiInput {
    session: &mut BidiSession,
    context_id_buf: [128]u8,
    context_id_len: usize,
    keyboard: BidiKeyboard,
    mouse: BidiMouse,
    fn init(session: &mut BidiSession, context_id: &[]u8): BidiInput;
    fn contextId(): &[]u8;
    fn performActionsRaw(_: auto, actions_json: &[]u8): void ! BidiError;
    fn releaseActions(_: auto): void ! BidiError;
    fn setFiles(_: auto, element_shared_id: &[]u8, files: &[]&[]u8): void ! BidiError;
}

export enum ClassicErrorCode {
    ElementClickIntercepted,
    ElementNotInteractable,
    InsecureCertificate,
    InvalidArgument,
    InvalidCookieDomain,
    InvalidElementState,
    InvalidSelector,
    InvalidSessionId,
    JavascriptError,
    MoveTargetOutOfBounds,
    NoSuchAlert,
    NoSuchCookie,
    NoSuchElement,
    NoSuchFrame,
    NoSuchShadowRoot,
    NoSuchWindow,
    ScriptTimeout,
    SessionNotCreated,
    StaleElementReference,
    DetachedShadowRoot,
    Timeout,
    UnableToSetCookie,
    UnableToCaptureScreen,
    UnexpectedAlertOpen,
    UnknownCommand,
    UnknownError,
    UnknownMethod,
    UnsupportedOperation
}

export enum DevToolsErrorKind {
    InvalidArgument,
    UnableToSetFileInput,
    InvalidSelector,
    NoSuchTarget,
    NoSuchSession,
    NoSuchAlert,
    NoSuchHandle,
    NoSuchNode,
    Unsupported,
    NoSuchHistoryEntry,
    NoSuchNetworkCollector,
    NoSuchNetworkData,
    NoSuchRequest,
    NoSuchScript,
    NavigationChangingDocument,
    UnableToCaptureScreen,
    Internal,
    Timeout
}

export fn classicErrorAsStr(code: ClassicErrorCode): string;
export fn classicErrorHttpStatus(code: ClassicErrorCode): u16;
export fn classicErrorFromStr(name: string): ClassicErrorCode?;
export fn classicErrorFromDevToolsKind(kind: DevToolsErrorKind): ClassicErrorCode;
export class ClassicError {
    code: ClassicErrorCode,
    message: string,
    stacktrace: string,
    has_data: bool,
    data_json: string,
    fn init(code: ClassicErrorCode, message: string): ClassicError;
    fn withData(code: ClassicErrorCode, message: string, data_json: string): ClassicError;
    fn errorName(): string;
    fn httpStatus(): u16;
}

export class WireJsonBuf {
    data: [MAX_WIRE_JSON_LEN]u8,
    len: usize,
    fn init(): WireJsonBuf;
    fn slice(): string;
    fn pushByte(_: auto, b: u8);
    fn pushStr(_: auto, s: string);
    fn pushJsonEscaped(_: auto, s: string);
    fn pushU64(_: auto, val: u64);
    fn pushI32(_: auto, val: i32);
}

export fn formatErrorResponse(err: ClassicError): WireJsonBuf;
export fn formatStatusResponse(ready: bool, message: string): WireJsonBuf;
export fn formatDeleteSessionResponse(): WireJsonBuf;
export fn formatNewSessionResponse(session_id: string, capabilities_json: string): WireJsonBuf;
export class ClassicTimeouts {
    has_script: bool,
    script: u64,
    has_page_load: bool,
    page_load: u64,
    has_implicit: bool,
    implicit: u64,
    fn defaults(): ClassicTimeouts;
    fn validate(): ClassicError?;
    fn toJson(): WireJsonBuf;
}

export enum ClassicPageLoadStrategy {
    None,
    Eager,
    Normal
}

export fn pageLoadStrategyAsStr(s: ClassicPageLoadStrategy): string;
export fn parsePageLoadStrategy(s: string): ClassicPageLoadStrategy?;
export enum ClassicPromptHandler {
    Accept,
    AcceptAndNotify,
    Dismiss,
    DismissAndNotify,
    Ignore
}

export fn parsePromptHandler(s: string): ClassicPromptHandler?;
export fn promptHandlerAsStr(h: ClassicPromptHandler): string;
export fn promptHandlerShouldNotify(h: ClassicPromptHandler): bool;
export class ClassicUnhandledPromptBehavior {
    default_handler: ClassicPromptHandler,
    alert: ClassicPromptHandler?,
    before_unload: ClassicPromptHandler?,
    confirm: ClassicPromptHandler?,
    file: ClassicPromptHandler?,
    prompt: ClassicPromptHandler?,
    file_uses_default_handler: bool,
    fn defaults(): ClassicUnhandledPromptBehavior;
    fn fromString(s: string): ClassicUnhandledPromptBehavior?;
    fn setForPromptType(_: auto, prompt_type: string, handler_str: string): ClassicError?;
    fn handlerForPromptType(prompt_type: string): ClassicPromptHandler;
}

export class ClassicWindowRect {
    x: i32,
    y: i32,
    width: u32,
    height: u32,
    fn withUpdate(update: ClassicWindowRectUpdate): ClassicWindowRect;
    fn toJson(): WireJsonBuf;
}

export class ClassicWindowRectUpdate {
    x: i32?,
    y: i32?,
    width: u32?,
    height: u32?,
}

export enum ClassicWindowState {
    Maximized,
    Minimized,
    Fullscreen
}

export fn classicWindowRectForState(current: ClassicWindowRect, state: ClassicWindowState): ClassicWindowRect;
export class ClassicCookie {
    name: string,
    value: string,
    path: string,
    domain: string,
    secure: bool,
    http_only: bool,
    same_site: string,
    has_expiry: bool,
    expiry: u64,
}

export fn validateCookie(cookie: ClassicCookie): ClassicError?;
export fn cdpNodeIdFromClassicElementId(element_id: string): u32?;
export fn cdpNodeIdFromClassicShadowRootId(shadow_id: string): u32?;
export fn classicElementId(node_id: u32): WireJsonBuf;
export fn classicShadowRootId(node_id: u32): WireJsonBuf;
export fn validateLocatorStrategy(using: string, value: string): ClassicError?;
export class ClassicSessionState {
    active: bool,
    session_id: string,
    current_target_id: string?,
    current_frame_id: string?,
    timeouts: ClassicTimeouts,
    page_load_strategy: ClassicPageLoadStrategy,
    unhandled_prompt_behavior: ClassicUnhandledPromptBehavior,
}

export class ClassicSessionRegistry {
    sessions: [MAX_CLASSIC_SESSIONS]ClassicSessionState,
    count: usize,
    fn init(): ClassicSessionRegistry;
    fn sessionCount(): usize;
    fn createSession(_: auto, session_id: string, page_load_strategy: ClassicPageLoadStrategy, unhandled_prompt_behavior: ClassicUnhandledPromptBehavior, initial_timeouts: ClassicTimeouts): bool;
    fn findIndex(session_id: string): usize?;
    fn hasSession(session_id: string): bool;
    fn releaseSession(_: auto, session_id: string): bool;
    fn setCurrentTargetId(_: auto, session_id: string, target_id: string): bool;
    fn currentTargetId(session_id: string): string?;
    fn setCurrentFrameId(_: auto, session_id: string, frame_id: string?): bool;
    fn currentFrameId(session_id: string): string?;
    fn timeouts(session_id: string): ClassicTimeouts?;
    fn setTimeouts(_: auto, session_id: string, new_timeouts: ClassicTimeouts): bool;
    fn pageLoadStrategy(session_id: string): ClassicPageLoadStrategy?;
}

export enum HttpMethod {
    Get,
    Post,
    Delete,
    Put,
    Other
}

export fn parseHttpMethod(method: string): HttpMethod;
export enum ClassicEndpoint {
    Status,
    NewSession,
    DeleteSession,
    GetTimeouts,
    SetTimeouts,
    NavigateTo,
    GetCurrentUrl,
    Back,
    Forward,
    Refresh,
    GetTitle,
    GetWindowHandle,
    CloseWindow,
    SwitchToWindow,
    GetWindowHandles,
    NewWindow,
    SwitchToFrame,
    SwitchToParentFrame,
    GetWindowRect,
    SetWindowRect,
    MaximizeWindow,
    MinimizeWindow,
    FullscreenWindow,
    GetActiveElement,
    GetElementShadowRoot,
    FindElement,
    FindElements,
    FindElementFromElement,
    FindElementsFromElement,
    FindElementFromShadowRoot,
    FindElementsFromShadowRoot,
    IsElementSelected,
    GetElementAttribute,
    GetElementProperty,
    GetElementCssValue,
    GetElementText,
    GetElementTagName,
    GetElementRect,
    IsElementEnabled,
    GetComputedRole,
    GetComputedLabel,
    IsElementDisplayed,
    ElementClick,
    ElementClear,
    ElementSendKeys,
    GetPageSource,
    ExecuteScript,
    ExecuteAsyncScript,
    GetAllCookies,
    GetNamedCookie,
    AddCookie,
    DeleteCookie,
    DeleteAllCookies,
    PerformActions,
    ReleaseActions,
    DismissAlert,
    AcceptAlert,
    GetAlertText,
    SendAlertText,
    TakeScreenshot,
    TakeElementScreenshot,
    PrintPage
}

export class ClassicRouteMatch {
    ok: bool,
    endpoint: ClassicEndpoint,
    session_id: string,
    element_id: string,
    shadow_id: string,
    name: string,
    err: ClassicError,
    fn matched(endpoint: ClassicEndpoint, session_id: string, element_id: string, shadow_id: string, name: string): ClassicRouteMatch;
    fn unknownCommand(msg: string): ClassicRouteMatch;
    fn unknownMethod(msg: string): ClassicRouteMatch;
}

export fn matchClassicRoute(method: HttpMethod, path: string): ClassicRouteMatch;
export fn matchClassicRouteStr(method_str: string, path: string): ClassicRouteMatch;
export class ClassicProxyConfig {
    proxy_type: string,
    proxy_autoconfig_url: string,
    http_proxy: string,
    ssl_proxy: string,
    ftp_proxy: string,
    socks_proxy: string,
    has_socks_version: bool,
    socks_version: i32,
}

export fn validateProxyConfig(proxy: ClassicProxyConfig): ClassicError?;
export class ClassicCapabilitySet {
    has_browser_name: bool,
    browser_name: string?,
    invalid_browser_name_type: bool,
    has_browser_version: bool,
    browser_version: string?,
    has_platform_name: bool,
    platform_name: string?,
    has_accept_insecure_certs: bool,
    accept_insecure_certs: bool,
    has_page_load_strategy: bool,
    page_load_strategy_str: string,
    has_proxy: bool,
    proxy: ClassicProxyConfig,
    has_timeouts: bool,
    timeouts: ClassicTimeouts,
    has_strict_file_interactability: bool,
    strict_file_interactability: bool,
    has_set_window_rect: bool,
    set_window_rect: bool,
    has_unhandled_prompt_behavior: bool,
    unhandled_prompt_behavior_str: string,
    has_unhandled_prompt_behavior_obj: bool,
    unhandled_prompt_behavior_obj: ClassicUnhandledPromptBehavior,
    fn empty(): ClassicCapabilitySet;
}

export class ClassicCapabilitiesRequest {
    always_match: ClassicCapabilitySet,
    has_first_match: bool,
    first_match: [MAX_FIRST_MATCH_CANDIDATES]ClassicCapabilitySet,
    first_match_len: usize,
    fn init(): ClassicCapabilitiesRequest;
    fn addFirstMatch(_: auto, candidate: ClassicCapabilitySet): bool;
}

export class ClassicMatchedCapabilities {
    browser_name: string,
    browser_version: string,
    platform_name: string,
    accept_insecure_certs: bool,
    page_load_strategy: ClassicPageLoadStrategy,
    has_proxy: bool,
    proxy: ClassicProxyConfig,
    timeouts: ClassicTimeouts,
    strict_file_interactability: bool,
    set_window_rect: bool,
    unhandled_prompt_behavior: ClassicUnhandledPromptBehavior,
}

export class CapabilityNegotiationResult {
    ok: bool,
    matched: ClassicMatchedCapabilities,
    err: ClassicError,
    fn success(m: ClassicMatchedCapabilities): CapabilityNegotiationResult;
    fn failure(e: ClassicError): CapabilityNegotiationResult;
}

export fn validateCapabilitySet(cap: ClassicCapabilitySet): ClassicError?;
export fn hasCapabilityConflict(a: ClassicCapabilitySet, b: ClassicCapabilitySet): bool;
export fn negotiateCapabilitiesWithTarget(req: ClassicCapabilitiesRequest, target_browser: string, target_platform: string): CapabilityNegotiationResult;
export fn negotiateCapabilities(req: ClassicCapabilitiesRequest): CapabilityNegotiationResult;
export class ClassicWebDriverKey {
    key: string,
    location: u32,
    code: string,
    text: string,
    modifier_mask: u8,
    fn textKey(key: string, code: string, text: string): ClassicWebDriverKey;
    fn namedKey(key: string, code: string): ClassicWebDriverKey;
    fn modifierKey(key: string, code: string, mask: u8): ClassicWebDriverKey;
    fn isModifier(): bool;
    fn shouldInsertText(modifiers: u8): bool;
    fn eventKey(modifiers: u8): string;
    fn inputText(modifiers: u8): string;
}

export fn shiftedAsciiSingleChar(s: string): string?;
export class DecodedUtf8Char {
    ok: bool,
    codepoint: u32,
    byte_len: usize,
}

export fn decodeUtf8At(s: string, offset: usize): DecodedUtf8Char;
export fn webdriverKeyForCodepoint(cp: u32, raw_slice: string): ClassicWebDriverKey;
export fn parseSingleWebDriverKey(value: string): ClassicWebDriverKey?;
export class ClassicViewportPoint {
    x: f64,
    y: f64,
}

export class ClassicViewportBounds {
    width: f64,
    height: f64,
    fn contains(pt: ClassicViewportPoint): bool;
}

export class ClassicElementOriginEntry {
    element_id: string,
    point: ClassicViewportPoint,
}

export class ClassicElementOriginMap {
    entries: [MAX_ELEMENT_ORIGINS]ClassicElementOriginEntry,
    len: usize,
    fn init(): ClassicElementOriginMap;
    fn set(_: auto, element_id: string, x: f64, y: f64): bool;
    fn get(element_id: string): ClassicViewportPoint?;
}

export enum ClassicInputSourceKind {
    None,
    Key,
    Pointer,
    Wheel
}

export enum ClassicPointerType {
    Mouse,
    Pen,
    Touch
}

export fn parsePointerType(s: string): ClassicPointerType?;
export enum ClassicActionOriginKind {
    Viewport,
    Pointer,
    Element
}

export enum ClassicActionStepKind {
    Pause,
    KeyDown,
    KeyUp,
    PointerMove,
    PointerDown,
    PointerUp,
    Scroll
}

export class ClassicActionStep {
    kind: ClassicActionStepKind,
    duration_ms: u64,
    key_value: string,
    origin_kind: ClassicActionOriginKind,
    origin_element_id: string,
    x: f64,
    y: f64,
    button: i32,
    pressure: f64,
    tilt_x: f64,
    tilt_y: f64,
    twist: f64,
    delta_x: f64,
    delta_y: f64,
    fn pause(duration_ms: u64): ClassicActionStep;
    fn keyDown(value: string): ClassicActionStep;
    fn keyUp(value: string): ClassicActionStep;
    fn pointerMove(origin: ClassicActionOriginKind, x: f64, y: f64, duration_ms: u64): ClassicActionStep;
    fn pointerMoveElement(element_id: string, x: f64, y: f64, duration_ms: u64): ClassicActionStep;
    fn pointerDown(button: i32): ClassicActionStep;
    fn pointerUp(button: i32): ClassicActionStep;
    fn scroll(origin: ClassicActionOriginKind, x: f64, y: f64, delta_x: f64, delta_y: f64, duration_ms: u64): ClassicActionStep;
}

export class ClassicActionSourceSpec {
    id: string,
    kind: ClassicInputSourceKind,
    pointer_type: ClassicPointerType,
    steps: [MAX_ACTIONS_PER_SOURCE]ClassicActionStep,
    len: usize,
    fn init(id: string, kind: ClassicInputSourceKind, pointer_type: ClassicPointerType): ClassicActionSourceSpec;
    fn push(_: auto, step: ClassicActionStep): bool;
}

export enum ClassicInputEventKind {
    KeyDown,
    KeyUp,
    MouseMove,
    MouseDown,
    MouseUp,
    Wheel,
    TouchStart,
    TouchMove,
    TouchEnd
}

export class ClassicTouchPoint {
    id: i32,
    x: f64,
    y: f64,
}

export class ClassicInputEvent {
    kind: ClassicInputEventKind,
    source_id: string,
    key: string,
    code: string,
    text: string,
    location: u32,
    modifiers: u8,
    auto_repeat: bool,
    pointer_type: ClassicPointerType,
    x: f64,
    y: f64,
    button: i32,
    buttons: i32,
    click_count: i32,
    pressure: f64,
    delta_x: f64,
    delta_y: f64,
    touch_points: [MAX_TOUCH_POINTS]ClassicTouchPoint,
    touch_points_len: usize,
}

export class ClassicActionTick {
    events: [MAX_EVENTS_PER_TICK]ClassicInputEvent,
    len: usize,
    duration_ms: u64,
    fn init(): ClassicActionTick;
    fn pushEvent(_: auto, ev: ClassicInputEvent);
}

export class ClassicPerformActionsResult {
    ok: bool,
    ticks: [MAX_TICKS]ClassicActionTick,
    tick_count: usize,
    err: ClassicError,
    fn failure(e: ClassicError): ClassicPerformActionsResult;
}

export fn pointerButtonMask(button: i32): i32;
export class ClassicActionState {
    key_sources: [MAX_ACTION_SOURCES]KeySourceState,
    pointer_sources: [MAX_ACTION_SOURCES]PointerSourceState,
    wheel_source_ids: [MAX_ACTION_SOURCES]string,
    wheel_source_len: usize,
    none_source_ids: [MAX_ACTION_SOURCES]string,
    none_source_len: usize,
    next_touch_id: i32,
    cancel_list: [MAX_CANCEL_ENTRIES]CancelEntry,
    cancel_len: usize,
    fn init(): ClassicActionState;
    fn cloneState(): ClassicActionState;
    fn copyFrom(_: auto, other: ClassicActionState);
    fn reset(_: auto);
    fn cancelCount(): usize;
    fn findKeySource(id: string): usize?;
    fn findPointerSource(id: string): usize?;
    fn hasWheelSource(id: string): bool;
    fn hasNoneSource(id: string): bool;
    fn ensureKeySource(_: auto, id: string): usize?;
    fn ensurePointerSource(_: auto, id: string, ptype: ClassicPointerType): usize?;
    fn ensureWheelSource(_: auto, id: string);
    fn ensureNoneSource(_: auto, id: string);
    fn pushCancel(_: auto, entry: CancelEntry);
    fn pointerPosition(id: string): ClassicViewportPoint?;
    fn pointerButtons(id: string): i32?;
    fn keyModifiers(id: string): u8?;
}

export fn performActionsTicks(sources: &[]ClassicActionSourceSpec, origins: ClassicElementOriginMap, viewport: ClassicViewportBounds?, state: &mut ClassicActionState): ClassicPerformActionsResult;
export fn releaseActionsCommands(state: &mut ClassicActionState): ClassicActionTick;
export fn elementSendKeysInputEvents(text: string): ClassicActionTick;
