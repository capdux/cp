// Type definitions for CP

export enum ErrorCode {
    InvalidArgument = 0,
    InvalidSelector = 1,
    InvalidSessionId = 2,
    InvalidWebExtension = 3,
    MoveTargetOutOfBounds = 4,
    NoSuchAlert = 5,
    NoSuchElement = 6,
    NoSuchFrame = 7,
    NoSuchHandle = 8,
    NoSuchHistoryEntry = 9,
    NoSuchIntercept = 10,
    NoSuchNetworkCollector = 11,
    NoSuchNetworkData = 12,
    NoSuchNode = 13,
    NoSuchRequest = 14,
    NoSuchScript = 15,
    NoSuchStoragePartition = 16,
    NoSuchUserContext = 17,
    NoSuchWebExtension = 18,
    SessionNotCreated = 19,
    UnableToCaptureScreen = 20,
    UnableToCloseBrowser = 21,
    UnableToSetCookie = 22,
    UnableToSetFileInput = 23,
    UnavailableNetworkData = 24,
    UnderspecifiedStoragePartition = 25,
    UnknownCommand = 26,
    UnknownError = 27,
    UnsupportedOperation = 28
}

export fn errorCodeStr(code: ErrorCode): string;
export fn parseErrorCode(raw: string): ErrorCode;
export struct BidiException {
    errorCode: ErrorCode,
    message: string,
    stacktrace: string,
    fn invalidArgument(msg: string): BidiException;
    fn noSuchFrame(msg: string): BidiException;
    fn noSuchNode(msg: string): BidiException;
    fn noSuchScript(msg: string): BidiException;
    fn noSuchIntercept(msg: string): BidiException;
    fn noSuchRequest(msg: string): BidiException;
    fn noSuchUserContext(msg: string): BidiException;
    fn unknownCommand(msg: string): BidiException;
    fn unsupportedOperation(msg: string): BidiException;
    fn toErrorResponseJson(alloc: std.mem.Allocator, commandId: u64): ![]u8;
}

export enum BidiMessageType {
    Command = 0,
    Success = 1,
    Error = 2,
    Event = 3
}

export struct BidiCommand {
    id: u64,
    method: string,
    paramsJson: string,
    channel: string,
}

export struct BidiOutgoingMessage {
    msgType: BidiMessageType,
    id: u64,
    method: string,
    payloadJson: string,
    errorCode: ErrorCode,
    errorMessage: string,
    channel: string,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export fn extractBidiDomain(methodOrEvent: string): string;
export fn extractBidiAction(methodOrEvent: string): string;
export struct BoundedStringBuffer {
    capacity: usize,
    items: std.ArrayListUnmanaged(string),
    evictedCount: u64,
    fn init(capacity: usize): BoundedStringBuffer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, value: string): !void;
    fn len(): usize;
    fn clear(_: auto);
}

export enum DeferredState {
    Pending = 0,
    Resolved = 1,
    Rejected = 2
}

export struct DeferredString {
    state: DeferredState,
    value: string,
    errorMessage: string,
    fn init(): DeferredString;
    fn resolve(_: auto, val: string);
    fn reject(_: auto, errMsg: string);
    fn isFinished(): bool;
}

export struct IdWrapper {
    counter: u64,
    fn init(): IdWrapper;
    fn nextId(_: auto): u64;
}

export struct CooperativeMutex {
    locked: bool,
    ownerId: u64,
    waiterCount: usize,
    acquisitions: u64,
    fn init(): CooperativeMutex;
    fn tryLock(_: auto, ownerId: u64): bool;
    fn unlock(_: auto, ownerId: u64): bool;
}

export struct ProcessingQueue {
    pending: std.ArrayListUnmanaged(string),
    processed: u64,
    isProcessing: bool,
    fn init(): ProcessingQueue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn enqueue(_: auto, alloc: std.mem.Allocator, item: string): !void;
    fn drainNext(_: auto): string?;
    fn pendingCount(): usize;
}

export fn cmToInches(cm: f64): f64;
export fn inchesToCm(inches: f64): f64;
export fn pxToInches(px: f64): f64;
export fn countUtf8Codepoints(s: string): usize;
export struct UuidGenerator {
    state: u64,
    fn init(seed: u64): UuidGenerator;
    fn nextU64(_: auto): u64;
    fn generate(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export struct ParsedBidiUrl {
    protocol: string,
    hostname: string,
    port: string,
    pathname: string,
    search: string,
    valid: bool,
}

export fn parseBidiUrl(raw: string): ParsedBidiUrl;
export fn defaultPortForProtocol(proto: string): string;
export struct EmitterListener {
    id: u64,
    eventName: string,
    once: bool,
    active: bool,
    fireCount: u64,
}

export struct BidiEventEmitter {
    listeners: std.ArrayListUnmanaged(EmitterListener),
    nextId: u64,
    fn init(): BidiEventEmitter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn on(_: auto, alloc: std.mem.Allocator, eventName: string): !u64;
    fn once(_: auto, alloc: std.mem.Allocator, eventName: string): !u64;
    fn off(_: auto, id: u64): bool;
    fn emit(_: auto, eventName: string): usize;
}

export enum CdpTargetKind {
    Browser = 0,
    Page = 1,
    Iframe = 2,
    Worker = 3,
    ServiceWorker = 4,
    SharedWorker = 5,
    Other = 6
}

export fn parseCdpTargetKind(raw: string): CdpTargetKind;
export struct CdpCommandMessage {
    id: u64,
    method: string,
    paramsJson: string,
    sessionId: string,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export struct CdpIncomingMessage {
    isEvent: bool,
    id: u64,
    method: string,
    sessionId: string,
    resultJson: string,
    errorCode: i32,
    errorMessage: string,
}

export struct CdpTarget {
    targetId: string,
    sessionId: string,
    parentTargetId: string,
    browserContextId: string,
    kind: CdpTargetKind,
    url: string,
    title: string,
    attached: bool,
    networkEnabled: bool,
    runtimeEnabled: bool,
    pageEnabled: bool,
    fetchEnabled: bool,
    fn isWindowTarget(): bool;
    fn isWorkerTarget(): bool;
}

export struct PendingCdpRequest {
    id: u64,
    method: string,
    sessionId: string,
    completed: bool,
    hasError: bool,
    resultJson: string,
    errorMessage: string,
}

export struct CdpConnection {
    nextId: u64,
    pending: std.ArrayListUnmanaged(PendingCdpRequest),
    sentCommands: std.ArrayListUnmanaged(CdpCommandMessage),
    receivedEvents: std.ArrayListUnmanaged(CdpIncomingMessage),
    closed: bool,
    fn init(): CdpConnection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn sendCommand(_: auto, alloc: std.mem.Allocator, sessionId: string, method: string, paramsJson: string): !u64;
    fn onMessage(_: auto, alloc: std.mem.Allocator, msg: CdpIncomingMessage): !bool;
    fn getPendingResult(id: u64): PendingCdpRequest?;
    fn close(_: auto);
}

export struct CdpTargetManager {
    targets: std.ArrayListUnmanaged(CdpTarget),
    autoAttachEnabled: bool,
    fn init(): CdpTargetManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attachTarget(_: auto, alloc: std.mem.Allocator, target: CdpTarget): !void;
    fn detachBySession(_: auto, sessionId: string): bool;
    fn findByTargetId(targetId: string): CdpTarget?;
    fn findBySessionId(sessionId: string): CdpTarget?;
    fn enableBidiDomains(_: auto, alloc: std.mem.Allocator, conn: &mut CdpConnection, targetId: string): !bool;
    fn activeTargetCount(): usize;
}

export struct BidiSubscription {
    id: string,
    eventName: string,
    contextId: string,
    userContextId: string,
    priority: u64,
    active: bool,
}

export struct SubscriptionManager {
    subscriptions: std.ArrayListUnmanaged(BidiSubscription),
    nextPriority: u64,
    fn init(): SubscriptionManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn subscribe(_: auto, alloc: std.mem.Allocator, subId: string, eventName: string, contextId: string, userContextId: string): !void;
    fn unsubscribeById(_: auto, subId: string): bool;
    fn unsubscribeByAttributes(_: auto, eventName: string, contextId: string): usize;
    fn isSubscribed(eventName: string, contextId: string, userContextId: string): bool;
    fn activeCount(): usize;
}

export fn matchesEventName(pattern: string, eventName: string): bool;
export struct BufferedBidiEvent {
    eventName: string,
    contextId: string,
    userContextId: string,
    payloadJson: string,
    emitted: bool,
}

export struct EventManager {
    subscriptions: SubscriptionManager,
    buffer: std.ArrayListUnmanaged(BufferedBidiEvent),
    emittedEvents: std.ArrayListUnmanaged(BufferedBidiEvent),
    maxBufferSize: usize,
    fn init(maxBufferSize: usize): EventManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerEvent(_: auto, alloc: std.mem.Allocator, eventName: string, contextId: string, userContextId: string, payloadJson: string): !bool;
    fn subscribeAndReplay(_: auto, alloc: std.mem.Allocator, subId: string, eventName: string, contextId: string, userContextId: string): !usize;
}

export struct SessionStatusResult {
    ready: bool,
    message: string,
}

export struct SessionProcessor {
    sessionId: string,
    acceptInsecureCerts: bool,
    browserName: string,
    browserVersion: string,
    platformName: string,
    active: bool,
    fn init(sessionId: string): SessionProcessor;
    fn status(): SessionStatusResult;
    fn endSession(_: auto);
}

export enum ClientWindowState {
    Normal = 0,
    Maximized = 1,
    Minimized = 2,
    Fullscreen = 3
}

export fn clientWindowStateStr(s: ClientWindowState): string;
export fn parseClientWindowState(raw: string): ClientWindowState?;
export struct ClientWindowInfo {
    clientWindow: string,
    active: bool,
    state: ClientWindowState,
    x: i32,
    y: i32,
    width: u32,
    height: u32,
}

export enum DownloadBehaviorKind {
    Default = 0,
    Allowed = 1,
    Denied = 2
}

export struct DownloadBehavior {
    kind: DownloadBehaviorKind,
    destinationFolder: string,
}

export struct UserContextInfo {
    userContextId: string,
    acceptInsecureCerts: bool,
    proxyUrl: string,
    downloadBehavior: DownloadBehavior,
    removed: bool,
}

export struct UserContextStorage {
    contexts: std.ArrayListUnmanaged(UserContextInfo),
    nextId: u64,
    fn init(alloc: std.mem.Allocator): !UserContextStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn createUserContext(_: auto, alloc: std.mem.Allocator, id: string, acceptInsecureCerts: bool, proxyUrl: string): !UserContextInfo;
    fn removeUserContext(_: auto, id: string): BidiException?;
    fn find(id: string): UserContextInfo?;
    fn activeCount(): usize;
}

export struct ContextConfig {
    scopeKey: string,
    acceptInsecureCerts: bool?,
    viewportWidth: u32?,
    viewportHeight: u32?,
    devicePixelRatio: f64?,
    userAgent: string?,
    timezone: string?,
    locale: string?,
    scriptingEnabled: bool?,
    offline: bool?,
    maxTouchPoints: u32?,
}

export struct ContextConfigStorage {
    configs: std.ArrayListUnmanaged(ContextConfig),
    fn init(): ContextConfigStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn upsert(_: auto, alloc: std.mem.Allocator, cfg: ContextConfig): !void;
    fn getByScope(scopeKey: string): ContextConfig?;
    fn resolveUserAgent(ctxKey: string, ucKey: string): string?;
    fn resolveTimezone(ctxKey: string, ucKey: string): string?;
}

export enum ReadinessState {
    None = 0,
    Interactive = 1,
    Complete = 2
}

export fn parseReadinessState(raw: string): ReadinessState;
export enum CreateContextType {
    Tab = 0,
    Window = 1
}

export enum UserPromptType {
    Alert = 0,
    BeforeUnload = 1,
    Confirm = 2,
    Prompt = 3
}

export struct BidiViewport {
    width: u32,
    height: u32,
    devicePixelRatio: f64,
}

export struct PrintOptions {
    background: bool,
    marginTopCm: f64,
    marginBottomCm: f64,
    marginLeftCm: f64,
    marginRightCm: f64,
    landscape: bool,
    pageWidthCm: f64,
    pageHeightCm: f64,
    scale: f64,
    shrinkToFit: bool,
    pageRanges: string,
    fn validate(): BidiException?;
    fn paperWidthInches(): f64;
    fn paperHeightInches(): f64;
}

export struct ScreenshotClip {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    scale: f64,
}

export struct ActiveUserPrompt {
    open: bool,
    promptType: UserPromptType,
    message: string,
    defaultValue: string,
    accepted: bool,
    userText: string,
}

export struct BrowsingContextNode {
    id: string,
    parentId: string,
    userContextId: string,
    clientWindowId: string,
    originalOpener: string,
    url: string,
    targetId: string,
    sessionId: string,
    viewport: BidiViewport,
    prompt: ActiveUserPrompt,
    historyIndex: i32,
    historyLength: i32,
    closed: bool,
    fn isTopLevel(): bool;
}

export struct BrowsingContextStorage {
    contexts: std.ArrayListUnmanaged(BrowsingContextNode),
    fn init(): BrowsingContextStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addContext(_: auto, alloc: std.mem.Allocator, ctx: BrowsingContextNode): !void;
    fn findIndex(id: string): usize?;
    fn getContext(id: string): BrowsingContextNode?;
    fn getTopLevelId(id: string): string;
    fn getChildren(alloc: std.mem.Allocator, parentId: string): !std.ArrayListUnmanaged(BrowsingContextNode);
    fn closeContext(_: auto, id: string): BidiException?;
    fn setViewport(_: auto, id: string, vp: BidiViewport): BidiException?;
    fn traverseHistory(_: auto, id: string, delta: i32): BidiException?;
    fn openUserPrompt(_: auto, id: string, pType: UserPromptType, message: string, defaultVal: string): bool;
    fn handleUserPrompt(_: auto, id: string, accept: bool, userText: string): BidiException?;
    fn activeCount(): usize;
}

export enum NavigationPhase {
    Pending = 0,
    Started = 1,
    Committed = 2,
    DomContentLoaded = 3,
    Loaded = 4,
    FragmentNavigated = 5,
    Aborted = 6,
    Failed = 7
}

export struct NavigationEvent {
    eventName: string,
    contextId: string,
    navigationId: string,
    url: string,
    timestampMs: u64,
}

export struct NavigationRecord {
    navigationId: string,
    loaderId: string,
    contextId: string,
    url: string,
    phase: NavigationPhase,
    isSameDocument: bool,
    startedEmitted: bool,
    committedEmitted: bool,
    domContentLoadedEmitted: bool,
    loadEmitted: bool,
    terminalEmitted: bool,
    startedAtMs: u64,
    finishedAtMs: u64,
}

export struct NavigationTracker {
    contextId: string,
    currentUrl: string,
    records: std.ArrayListUnmanaged(NavigationRecord),
    emittedEvents: std.ArrayListUnmanaged(NavigationEvent),
    fn init(contextId: string, initialUrl: string): NavigationTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findByNavId(navId: string): usize?;
    fn findByLoaderId(loaderId: string): usize?;
    fn onNavigationStarted(_: auto, alloc: std.mem.Allocator, navId: string, loaderId: string, url: string, nowMs: u64): !void;
    fn onNavigationCommitted(_: auto, alloc: std.mem.Allocator, loaderId: string, finalUrl: string, nowMs: u64): !bool;
    fn onDomContentLoaded(_: auto, alloc: std.mem.Allocator, loaderId: string, nowMs: u64): !bool;
    fn onLoad(_: auto, alloc: std.mem.Allocator, loaderId: string, nowMs: u64): !bool;
    fn onSameDocumentNavigation(_: auto, alloc: std.mem.Allocator, navId: string, url: string, isFragment: bool, nowMs: u64): !void;
    fn onNavigationFailed(_: auto, alloc: std.mem.Allocator, navId: string, nowMs: u64): !bool;
}

export enum RealmType {
    Window = 0,
    DedicatedWorker = 1,
    SharedWorker = 2,
    ServiceWorker = 3,
    Worker = 4,
    PaintWorklet = 5,
    AudioWorklet = 6,
    Worklet = 7
}

export fn realmTypeStr(rt: RealmType): string;
export struct RealmInfo {
    realmId: string,
    origin: string,
    realmType: RealmType,
    browsingContextId: string,
    sandbox: string,
    executionContextId: i64,
    destroyed: bool,
}

export struct RealmStorage {
    realms: std.ArrayListUnmanaged(RealmInfo),
    fn init(): RealmStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRealm(_: auto, alloc: std.mem.Allocator, realm: RealmInfo): !void;
    fn findById(realmId: string): RealmInfo?;
    fn findWindowRealm(contextId: string, sandbox: string): RealmInfo?;
    fn deleteRealmsForContext(_: auto, contextId: string): usize;
    fn filterRealms(alloc: std.mem.Allocator, contextId: string, realmTypeOpt: RealmType?): !std.ArrayListUnmanaged(RealmInfo);
}

export struct PreloadScriptEntry {
    id: string,
    functionDeclaration: string,
    sandbox: string,
    contextId: string,
    userContextId: string,
    removed: bool,
}

export struct PreloadScriptStorage {
    scripts: std.ArrayListUnmanaged(PreloadScriptEntry),
    fn init(): PreloadScriptStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, entry: PreloadScriptEntry): !void;
    fn remove(_: auto, id: string): BidiException?;
    fn findForContext(alloc: std.mem.Allocator, contextId: string, userContextId: string): !std.ArrayListUnmanaged(PreloadScriptEntry);
}

export struct SharedId {
    frameId: string,
    documentId: string,
    backendNodeId: i64,
    valid: bool,
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn parseSharedId(raw: string): SharedId;
export struct JsStackFrame {
    url: string,
    functionName: string,
    lineNumber: u32,
    columnNumber: u32,
}

export struct JsExceptionDetails {
    text: string,
    lineNumber: u32,
    columnNumber: u32,
    stackFrames: std.ArrayListUnmanaged(JsStackFrame),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InterceptPhase {
    BeforeRequestSent = 0,
    ResponseStarted = 1,
    AuthRequired = 2
}

export fn interceptPhaseStr(p: InterceptPhase): string;
export struct BidiUrlPattern {
    isExactString: bool,
    exactPattern: string,
    protocol: string,
    hostname: string,
    port: string,
    pathname: string,
    search: string,
    fn matches(url: string): bool;
}

export struct NetworkIntercept {
    id: string,
    onBeforeRequestSent: bool,
    onResponseStarted: bool,
    onAuthRequired: bool,
    contextId: string,
    pattern: BidiUrlPattern,
    removed: bool,
    fn matchesPhase(phase: InterceptPhase): bool;
}

export struct NetworkHeader {
    name: string,
    value: string,
}

export struct NetworkRequestRecord {
    requestId: string,
    contextId: string,
    navigationId: string,
    url: string,
    method: string,
    statusCode: u16,
    statusText: string,
    redirectCount: u32,
    isBlocked: bool,
    blockedPhase: InterceptPhase?,
    completed: bool,
    failed: bool,
    errorText: string,
    requestBody: string,
    responseBody: string,
}

export enum CacheBehavior {
    Default = 0,
    Bypass = 1
}

export struct DataCollectorEntry {
    id: string,
    collectRequest: bool,
    collectResponse: bool,
    maxEncodedDataSize: usize,
    currentStoredBytes: usize,
    contextId: string,
    removed: bool,
}

export struct NetworkStorage {
    intercepts: std.ArrayListUnmanaged(NetworkIntercept),
    requests: std.ArrayListUnmanaged(NetworkRequestRecord),
    collectors: std.ArrayListUnmanaged(DataCollectorEntry),
    cacheBehavior: CacheBehavior,
    fn init(): NetworkStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addIntercept(_: auto, alloc: std.mem.Allocator, intercept: NetworkIntercept): !void;
    fn removeIntercept(_: auto, id: string): BidiException?;
    fn matchingIntercepts(alloc: std.mem.Allocator, url: string, phase: InterceptPhase, contextId: string): !std.ArrayListUnmanaged(string);
    fn recordRequest(_: auto, alloc: std.mem.Allocator, req: NetworkRequestRecord): !void;
    fn findRequestIndex(requestId: string): usize?;
    fn unblockRequest(_: auto, requestId: string, failText: string): BidiException?;
    fn addCollector(_: auto, alloc: std.mem.Allocator, col: DataCollectorEntry): !void;
    fn removeCollector(_: auto, id: string): BidiException?;
}

export enum CookieSameSite {
    Strict = 0,
    Lax = 1,
    None = 2,
    Default = 3
}

export fn sameSiteStr(s: CookieSameSite): string;
export struct BidiCookie {
    name: string,
    value: string,
    domain: string,
    path: string,
    httpOnly: bool,
    secure: bool,
    sameSite: CookieSameSite,
    expiry: u64?,
    userContextId: string,
    sourceOrigin: string,
    fn byteSize(): usize;
}

export struct CookieFilter {
    name: string,
    value: string,
    domain: string,
    path: string,
    httpOnly: bool?,
    secure: bool?,
    sameSite: CookieSameSite?,
    userContextId: string,
    fn matches(c: BidiCookie): bool;
}

export fn domainMatches(cookieDomain: string, targetDomain: string): bool;
export struct CookieStorage {
    cookies: std.ArrayListUnmanaged(BidiCookie),
    fn init(): CookieStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCookie(_: auto, alloc: std.mem.Allocator, cookie: BidiCookie): !BidiException?;
    fn getCookies(alloc: std.mem.Allocator, filter: CookieFilter): !std.ArrayListUnmanaged(BidiCookie);
    fn deleteCookies(_: auto, filter: CookieFilter): usize;
    fn count(): usize;
}

export struct KeyDefinition {
    key: string,
    code: string,
    keyCode: u32,
    shiftKey: string,
    location: u8,
    isModifier: bool,
}

export fn lookupUsKey(keyName: string): KeyDefinition?;
export fn normalizeWebDriverPuaKey(codepoint: u21): string?;
export fn modifierBitForKey(keyName: string): u8;
export enum InputSourceKind {
    None = 0,
    Key = 1,
    Pointer = 2,
    Wheel = 3
}

export enum PointerSubType {
    Mouse = 0,
    Pen = 1,
    Touch = 2
}

export enum ActionOriginKind {
    Viewport = 0,
    Pointer = 1,
    Element = 2
}

export enum ActionStepKind {
    Pause = 0,
    KeyDown = 1,
    KeyUp = 2,
    PointerDown = 3,
    PointerUp = 4,
    PointerMove = 5,
    WheelScroll = 6
}

export struct InputActionStep {
    sourceId: string,
    sourceKind: InputSourceKind,
    stepKind: ActionStepKind,
    keyValue: string,
    button: u8,
    x: f64,
    y: f64,
    deltaX: f64,
    deltaY: f64,
    durationMs: u64,
    origin: ActionOriginKind,
}

export struct InputSourceState {
    id: string,
    kind: InputSourceKind,
    pointerType: PointerSubType,
    x: f64,
    y: f64,
    pressedButtonsMask: u16,
    modifiersMask: u8,
    pressedKeys: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isKeyPressed(k: string): bool;
    fn pressKey(_: auto, alloc: std.mem.Allocator, k: string): !void;
    fn releaseKey(_: auto, k: string);
    fn pressButton(_: auto, button: u8);
    fn releaseButton(_: auto, button: u8);
}

export struct DispatchedInputEvent {
    cdpMethod: string,
    eventType: string,
    key: string,
    code: string,
    keyCode: u32,
    modifiers: u8,
    x: f64,
    y: f64,
    deltaX: f64,
    deltaY: f64,
    button: u8,
}

export struct InputActionDispatcher {
    contextId: string,
    sources: std.ArrayListUnmanaged(InputSourceState),
    dispatchedEvents: std.ArrayListUnmanaged(DispatchedInputEvent),
    totalTicks: u64,
    fn init(contextId: string): InputActionDispatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getOrCreateSource(_: auto, alloc: std.mem.Allocator, id: string, kind: InputSourceKind): !usize;
    fn dispatchStep(_: auto, alloc: std.mem.Allocator, step: InputActionStep): !void;
    fn releaseAll(_: auto, alloc: std.mem.Allocator): !usize;
}

export enum BidiLogLevel {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3
}

export fn bidiLogLevelStr(l: BidiLogLevel): string;
export fn consoleMethodToLogLevel(method: string): BidiLogLevel;
export struct BidiLogEntry {
    entryType: string,
    level: BidiLogLevel,
    method: string,
    text: string,
    realmId: string,
    contextId: string,
    timestampMs: u64,
}

export struct LogManager {
    entries: std.ArrayListUnmanaged(BidiLogEntry),
    fn init(): LogManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onConsoleApiCalled(_: auto, alloc: std.mem.Allocator, method: string, text: string, realmId: string, contextId: string, timestampMs: u64): !BidiLogEntry;
    fn onExceptionThrown(_: auto, alloc: std.mem.Allocator, text: string, realmId: string, contextId: string, timestampMs: u64): !BidiLogEntry;
}

export struct GeolocationOverride {
    latitude: f64,
    longitude: f64,
    accuracy: f64,
    altitude: f64?,
    heading: f64?,
    speed: f64?,
    fn validate(): BidiException?;
}

export enum ScreenOrientationType {
    PortraitPrimary = 0,
    PortraitSecondary = 1,
    LandscapePrimary = 2,
    LandscapeSecondary = 3
}

export struct ScreenOrientationOverride {
    orientationType: ScreenOrientationType,
    naturalAngle: u16,
}

export enum ForcedColorsTheme {
    None = 0,
    Light = 1,
    Dark = 2
}

export struct EmulationState {
    scopeId: string,
    geolocation: GeolocationOverride?,
    locale: string?,
    timezone: string?,
    userAgent: string?,
    scriptingEnabled: bool,
    offline: bool,
    maxTouchPoints: u32?,
    screenOrientation: ScreenOrientationOverride?,
    forcedColors: ForcedColorsTheme,
}

export struct EmulationProcessor {
    states: std.ArrayListUnmanaged(EmulationState),
    fn init(): EmulationProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getOrCreate(_: auto, alloc: std.mem.Allocator, scopeId: string): !usize;
    fn setGeolocationOverride(_: auto, alloc: std.mem.Allocator, scopeId: string, coords: GeolocationOverride?): !BidiException?;
    fn setTimezoneOverride(_: auto, alloc: std.mem.Allocator, scopeId: string, tz: string?): !void;
    fn setLocaleOverride(_: auto, alloc: std.mem.Allocator, scopeId: string, locale: string?): !void;
    fn setUserAgentOverride(_: auto, alloc: std.mem.Allocator, scopeId: string, ua: string?): !void;
    fn setNetworkConditions(_: auto, alloc: std.mem.Allocator, scopeId: string, offline: bool): !void;
    fn setScriptingEnabled(_: auto, alloc: std.mem.Allocator, scopeId: string, enabled: bool): !void;
    fn getState(scopeId: string): EmulationState?;
}

export enum PermissionState {
    Granted = 0,
    Denied = 1,
    Prompt = 2
}

export struct PermissionGrant {
    origin: string,
    permissionName: string,
    state: PermissionState,
    userContextId: string,
}

export struct PermissionsProcessor {
    grants: std.ArrayListUnmanaged(PermissionGrant),
    fn init(): PermissionsProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setPermission(_: auto, alloc: std.mem.Allocator, origin: string, name: string, state: PermissionState, userContextId: string): !void;
    fn queryPermission(origin: string, name: string, userContextId: string): PermissionState;
}

export enum BluetoothAdapterState {
    Absent = 0,
    PoweredOff = 1,
    PoweredOn = 2
}

export struct SimulatedBluetoothPeripheral {
    address: string,
    name: string,
    connected: bool,
    rssi: i16,
}

export struct BluetoothProcessor {
    adapterState: BluetoothAdapterState,
    peripherals: std.ArrayListUnmanaged(SimulatedBluetoothPeripheral),
    fn init(): BluetoothProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn simulateAdapter(_: auto, state: BluetoothAdapterState);
    fn simulatePreconnectedPeripheral(_: auto, alloc: std.mem.Allocator, address: string, name: string): !void;
    fn findPeripheral(address: string): SimulatedBluetoothPeripheral?;
}

export enum ExtensionInstallKind {
    Path = 0,
    ArchivePath = 1,
    Base64 = 2
}

export struct InstalledExtension {
    id: string,
    kind: ExtensionInstallKind,
    source: string,
    uninstalled: bool,
}

export struct WebExtensionProcessor {
    extensions: std.ArrayListUnmanaged(InstalledExtension),
    nextId: u64,
    fn init(): WebExtensionProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn install(_: auto, alloc: std.mem.Allocator, extId: string, kind: ExtensionInstallKind, source: string): !BidiException?;
    fn uninstall(_: auto, extId: string): BidiException?;
    fn activeCount(): usize;
}

export struct AutofillAddress {
    fullName: string,
    streetAddress: string,
    city: string,
    postalCode: string,
    country: string,
    email: string,
}

export struct PrefetchStatusEvent {
    contextId: string,
    url: string,
    status: string,
}

export enum AclEffect {
    Allow = 0,
    Deny = 1
}

export struct AclRule {
    pattern: string,
    effect: AclEffect,
    reason: string,
}

export struct AclAuditEntry {
    method: string,
    clientId: string,
    allowed: bool,
    matchedPattern: string,
}

export struct AclManager {
    defaultEffect: AclEffect,
    rules: std.ArrayListUnmanaged(AclRule),
    auditLog: std.ArrayListUnmanaged(AclAuditEntry),
    deniedCount: u64,
    fn init(defaultEffect: AclEffect): AclManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, pattern: string, effect: AclEffect, reason: string): !void;
    fn checkAccess(_: auto, alloc: std.mem.Allocator, clientId: string, method: string): !bool;
}

export fn aclPatternMatches(pattern: string, method: string): bool;
export struct BidiServer {
    session: SessionProcessor,
    events: EventManager,
    userContexts: UserContextStorage,
    contextConfigs: ContextConfigStorage,
    contexts: BrowsingContextStorage,
    realms: RealmStorage,
    preloadScripts: PreloadScriptStorage,
    network: NetworkStorage,
    cookies: CookieStorage,
    logs: LogManager,
    emulation: EmulationProcessor,
    permissions: PermissionsProcessor,
    bluetooth: BluetoothProcessor,
    webExtensions: WebExtensionProcessor,
    acl: AclManager,
    cdpConn: CdpConnection,
    cdpTargets: CdpTargetManager,
    outgoingQueue: std.ArrayListUnmanaged(BidiOutgoingMessage),
    commandsProcessed: u64,
    fn init(alloc: std.mem.Allocator, sessionId: string): !BidiServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn processCommand(_: auto, alloc: std.mem.Allocator, cmd: BidiCommand): !BidiOutgoingMessage;
    fn emitEvent(_: auto, alloc: std.mem.Allocator, eventName: string, contextId: string, userContextId: string, payloadJson: string): !bool;
    fn popOutgoing(_: auto): BidiOutgoingMessage?;
}

export fn isKnownBidiMethod(method: string): bool;
export fn isKnownBidiEvent(eventName: string): bool;
export fn listMethodsForDomain(alloc: std.mem.Allocator, domain: string): !std.ArrayListUnmanaged(string);
export fn listEventsForDomain(alloc: std.mem.Allocator, domain: string): !std.ArrayListUnmanaged(string);
export enum ResultOwnership {
    None = 0,
    Root = 1
}

export enum ShadowTreeMode {
    None = 0,
    Open = 1,
    All = 2
}

export struct SerializationOptions {
    maxDomDepth: u32?,
    maxObjectDepth: u32?,
    includeShadowTree: ShadowTreeMode,
}

export enum BidiValueType {
    Undefined = 0,
    Null = 1,
    String = 2,
    Number = 3,
    Boolean = 4,
    BigInt = 5,
    Array = 6,
    Object = 7,
    RegExp = 8,
    Date = 9,
    Map = 10,
    Set = 11,
    Node = 12,
    Window = 13,
    Error = 14,
    Function = 15
}

export fn bidiValueTypeStr(t: BidiValueType): string;
export struct RemoteValue {
    valueType: BidiValueType,
    stringVal: string,
    numberVal: f64,
    boolVal: bool,
    handle: string,
    sharedId: string,
    internalId: string,
    fn fromString(s: string): RemoteValue;
    fn fromNumber(n: f64): RemoteValue;
    fn fromBool(b: bool): RemoteValue;
    fn fromNode(sharedId: string, handle: string): RemoteValue;
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export struct PinnedHandle {
    handle: string,
    realmId: string,
    cdpObjectId: string,
    disowned: bool,
}

export struct RemoteHandleRegistry {
    handles: std.ArrayListUnmanaged(PinnedHandle),
    fn init(): RemoteHandleRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pin(_: auto, alloc: std.mem.Allocator, handle: string, realmId: string, cdpObjectId: string): !void;
    fn disown(_: auto, realmId: string, handle: string): bool;
    fn activeCountForRealm(realmId: string): usize;
}

export struct ChannelBinding {
    channelId: string,
    ownership: ResultOwnership,
    messagesSent: u64,
}

export enum LocatorKind {
    Css = 0,
    XPath = 1,
    InnerText = 2,
    Accessibility = 3,
    Context = 4
}

export enum InnerTextMatchType {
    Full = 0,
    Partial = 1
}

export struct NodeLocator {
    kind: LocatorKind,
    value: string,
    ignoreCase: bool,
    matchType: InnerTextMatchType,
    a11yRole: string,
    a11yName: string,
    contextId: string,
    fn validate(): BidiException?;
}

export struct DomNodeSnapshot {
    sharedId: string,
    tagName: string,
    idAttr: string,
    classAttr: string,
    innerText: string,
    ariaRole: string,
    accessibleName: string,
    iframeContextId: string,
}

export fn locateMatchingNodes(alloc: std.mem.Allocator, nodes: &[]DomNodeSnapshot, locator: NodeLocator, maxNodeCount: usize): !std.ArrayListUnmanaged(string);
export fn cdpPageNavigateParams(alloc: std.mem.Allocator, url: string, frameId: string): ![]u8;
export fn cdpPageReloadParams(alloc: std.mem.Allocator, ignoreCache: bool): ![]u8;
export fn cdpHandleDialogParams(alloc: std.mem.Allocator, accept: bool, promptText: string): ![]u8;
export fn cdpSetViewportParams(alloc: std.mem.Allocator, width: u32, height: u32, dpr: f64, mobile: bool): ![]u8;
export fn cdpSetGeolocationParams(alloc: std.mem.Allocator, lat: f64, lon: f64, acc: f64): ![]u8;
export fn cdpSetTimezoneParams(alloc: std.mem.Allocator, tzId: string): ![]u8;
export fn cdpSetUserAgentParams(alloc: std.mem.Allocator, ua: string): ![]u8;
export fn cdpSetCacheDisabledParams(alloc: std.mem.Allocator, disabled: bool): ![]u8;
export fn cdpFetchFailRequestParams(alloc: std.mem.Allocator, requestId: string, errorReason: string): ![]u8;
export fn cdpFetchContinueRequestParams(alloc: std.mem.Allocator, requestId: string, urlOpt: string, methodOpt: string): ![]u8;
export fn cdpRuntimeEvaluateParams(alloc: std.mem.Allocator, expr: string, contextId: i64, awaitPromise: bool): ![]u8;
export fn cdpCreateTargetParams(alloc: std.mem.Allocator, url: string, browserContextId: string): ![]u8;
export fn cdpCloseTargetParams(alloc: std.mem.Allocator, targetId: string): ![]u8;
export fn cdpCaptureScreenshotParams(alloc: std.mem.Allocator, format: string, quality: u8, fromSurface: bool): ![]u8;
export enum InitiatorKind {
    Parser = 0,
    Script = 1,
    Preflight = 2,
    Other = 3
}

export fn initiatorKindStr(k: InitiatorKind): string;
export fn parseCdpInitiatorType(raw: string): InitiatorKind;
export struct RequestInitiator {
    kind: InitiatorKind,
    columnNumber: u32?,
    lineNumber: u32?,
    requestId: string,
}

export struct FetchTimingInfo {
    timeOrigin: f64,
    requestTime: f64,
    redirectStart: f64,
    redirectEnd: f64,
    fetchStart: f64,
    dnsStart: f64,
    dnsEnd: f64,
    connectStart: f64,
    connectEnd: f64,
    tlsStart: f64,
    requestStart: f64,
    responseStart: f64,
    responseEnd: f64,
    fn fromCdpTiming(timeOriginMs: f64, requestTimeSec: f64, dnsStartMs: f64, dnsEndMs: f64, connectStartMs: f64, connectEndMs: f64, sslStartMs: f64, sendStartMs: f64, receiveHeadersEndMs: f64): FetchTimingInfo;
    fn totalDurationMs(): f64;
    fn dnsDurationMs(): f64;
    fn connectDurationMs(): f64;
}

export struct AuthChallengeInfo {
    scheme: string,
    realm: string,
    isProxy: bool,
    origin: string,
}

export struct HeaderBag {
    items: std.ArrayListUnmanaged(NetworkHeader),
    fn init(): HeaderBag;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn append(_: auto, alloc: std.mem.Allocator, name: string, value: string): !void;
    fn set(_: auto, alloc: std.mem.Allocator, name: string, value: string): !void;
    fn get(name: string): string?;
    fn remove(_: auto, name: string): usize;
    fn computeHeadersSize(): usize;
    fn mergeOverrides(_: auto, alloc: std.mem.Allocator, overrides: &[]NetworkHeader): !void;
}

export fn parseCookieRequestHeader(alloc: std.mem.Allocator, cookieHeader: string): !std.ArrayListUnmanaged(NetworkHeader);
export enum RequestFsmPhase {
    Init = 0,
    BeforeRequestSent = 1,
    AuthRequired = 2,
    ResponseStarted = 3,
    ResponseCompleted = 4,
    FetchError = 5
}

export struct NetworkRequestFsm {
    requestId: string,
    fetchId: string,
    contextId: string,
    navigationId: string,
    url: string,
    method: string,
    destination: string,
    protocol: string,
    mimeType: string,
    statusCode: u16,
    statusText: string,
    fromCache: bool,
    isBlocked: bool,
    blockedPhase: InterceptPhase?,
    phase: RequestFsmPhase,
    redirectCount: u32,
    bodySize: usize,
    encodedBodySize: usize,
    initiator: RequestInitiator,
    timings: FetchTimingInfo,
    authChallenge: AuthChallengeInfo?,
    requestHeaders: HeaderBag,
    responseHeaders: HeaderBag,
    emittedEvents: std.ArrayListUnmanaged(string),
    matchedIntercepts: std.ArrayListUnmanaged(string),
    errorText: string,
    fn init(requestId: string, contextId: string, url: string, method: string): NetworkRequestFsm;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onRequestWillBeSent(_: auto, alloc: std.mem.Allocator, isRedirect: bool, newUrl: string, timestampMs: f64): !void;
    fn onFetchPaused(_: auto, alloc: std.mem.Allocator, fetchId: string, phase: InterceptPhase, interceptIds: &[]string): !void;
    fn onAuthRequired(_: auto, alloc: std.mem.Allocator, fetchId: string, challenge: AuthChallengeInfo): !void;
    fn onResponseReceived(_: auto, alloc: std.mem.Allocator, statusCode: u16, statusText: string, protocol: string, mimeType: string, fromCache: bool): !void;
    fn onLoadingFinished(_: auto, alloc: std.mem.Allocator, encodedBytes: usize, endTimeMs: f64): !void;
    fn onLoadingFailed(_: auto, alloc: std.mem.Allocator, errText: string): !void;
    fn continueRequest(_: auto, alloc: std.mem.Allocator, newUrl: string, newMethod: string, extraHeaders: &[]NetworkHeader): !bool;
    fn formatResponseSummaryJson(alloc: std.mem.Allocator): ![]u8;
}

export fn defaultHttpStatusText(code: u16): string;
export enum DownloadStatus {
    InProgress = 0,
    Complete = 1,
    Canceled = 2
}

export struct DownloadRecord {
    guid: string,
    contextId: string,
    navigationId: string,
    url: string,
    suggestedFilename: string,
    filepath: string,
    status: DownloadStatus,
    timestampMs: u64,
    fn formatEndEventJson(alloc: std.mem.Allocator): ![]u8;
}

export struct DownloadTracker {
    downloads: std.ArrayListUnmanaged(DownloadRecord),
    fn init(): DownloadTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onDownloadWillBegin(_: auto, alloc: std.mem.Allocator, guid: string, contextId: string, navId: string, url: string, suggestedFilename: string, nowMs: u64): !void;
    fn onDownloadEnd(_: auto, guid: string, completed: bool, filepath: string, nowMs: u64): DownloadRecord?;
    fn activeDownloadCount(): usize;
}

export struct SessionHistoryItem {
    entryId: i32,
    url: string,
    title: string,
}

export struct SessionHistoryStack {
    entries: std.ArrayListUnmanaged(SessionHistoryItem),
    currentIndex: isize,
    nextEntryId: i32,
    fn init(alloc: std.mem.Allocator, initialUrl: string): !SessionHistoryStack;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, url: string, title: string): !i32;
    fn replaceCurrent(_: auto, url: string, title: string);
    fn traverse(_: auto, delta: i32): SessionHistoryItem?;
    fn current(): SessionHistoryItem?;
    fn canGoBack(): bool;
    fn canGoForward(): bool;
}

export fn serializeBrowsingContextTree(alloc: std.mem.Allocator, storage: BrowsingContextStorage, rootId: string, maxDepth: u32?): ![]u8;
export fn countDescendants(alloc: std.mem.Allocator, storage: BrowsingContextStorage, rootId: string): !usize;
export struct PointerWaypoint {
    x: f64,
    y: f64,
    pressure: f64,
    tiltX: i32,
    tiltY: i32,
    twist: u16,
    elapsedMs: u64,
}

export fn interpolatePointerMove(alloc: std.mem.Allocator, x0: f64, y0: f64, x1: f64, y1: f64, durationMs: u64, stepIntervalMs: u64): !std.ArrayListUnmanaged(PointerWaypoint);
export fn validateViewportTarget(x: f64, y: f64, viewportWidth: f64, viewportHeight: f64): BidiException?;
export struct TouchContact {
    pointerId: u32,
    x: f64,
    y: f64,
    radiusX: f64,
    radiusY: f64,
    force: f64,
    active: bool,
}

export struct MultiTouchTracker {
    contacts: std.ArrayListUnmanaged(TouchContact),
    fn init(): MultiTouchTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn touchStart(_: auto, alloc: std.mem.Allocator, pointerId: u32, x: f64, y: f64, force: f64): !void;
    fn touchMove(_: auto, pointerId: u32, x: f64, y: f64): bool;
    fn touchEnd(_: auto, pointerId: u32): bool;
    fn activeTouchCount(): usize;
}

export struct TickSlice {
    tickIdx: usize,
    durationMs: u64,
    steps: std.ArrayListUnmanaged(InputActionStep),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export struct SourceActionSequence {
    sourceId: string,
    sourceKind: InputSourceKind,
    steps: std.ArrayListUnmanaged(InputActionStep),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildSynchronizedTicks(alloc: std.mem.Allocator, sequences: &[]SourceActionSequence): !std.ArrayListUnmanaged(TickSlice);
export fn requiresShiftOnUsLayout(ch: u8): bool;
export fn unshiftedBaseKey(ch: u8): u8;
export struct CdpFetchPattern {
    urlPattern: []u8,
    requestStage: string,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn bidiPatternToCdpFetchPattern(alloc: std.mem.Allocator, pat: BidiUrlPattern, phase: InterceptPhase): !CdpFetchPattern;
export struct TargetPreloadHandle {
    bidiScriptId: string,
    targetId: string,
    cdpScriptIdentifier: string,
    sandbox: string,
    removed: bool,
}

export struct PreloadTargetRegistry {
    handles: std.ArrayListUnmanaged(TargetPreloadHandle),
    fn init(): PreloadTargetRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerHandle(_: auto, alloc: std.mem.Allocator, bidiScriptId: string, targetId: string, cdpIdentifier: string, sandbox: string): !void;
    fn removeScriptOnAllTargets(_: auto, alloc: std.mem.Allocator, bidiScriptId: string): !std.ArrayListUnmanaged(TargetPreloadHandle);
    fn clearTarget(_: auto, targetId: string): usize;
}

export fn bootstrapTargetSession(alloc: std.mem.Allocator, conn: &mut CdpConnection, sessionId: string, kind: CdpTargetKind, enableFetch: bool, acceptInsecureCerts: bool): !usize;
export enum ProxyType {
    Direct = 0,
    AutoDetect = 1,
    Pac = 2,
    Manual = 3,
    System = 4
}

export fn parseProxyType(raw: string): ProxyType?;
export struct ProxyConfig {
    proxyType: ProxyType,
    proxyAutoconfigUrl: string,
    httpProxy: string,
    sslProxy: string,
    socksProxy: string,
    socksVersion: u8,
    noProxy: string,
    fn validate(): BidiException?;
}

export enum PromptHandlerAction {
    Accept = 0,
    Dismiss = 1,
    Ignore = 2
}

export fn parsePromptHandlerAction(raw: string): PromptHandlerAction?;
export struct UserPromptHandlerConfig {
    alert: PromptHandlerAction,
    beforeUnload: PromptHandlerAction,
    confirm: PromptHandlerAction,
    defaultAction: PromptHandlerAction,
    file: PromptHandlerAction,
    prompt: PromptHandlerAction,
}

export struct SessionNewParams {
    acceptInsecureCerts: bool,
    browserName: string,
    browserVersion: string,
    platformName: string,
    proxy: ProxyConfig?,
    unhandledPromptBehavior: UserPromptHandlerConfig,
    fn validate(): BidiException?;
}

export struct SessionSubscribeParams {
    events: std.ArrayListUnmanaged(string),
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct SessionUnsubscribeParams {
    subscriptions: std.ArrayListUnmanaged(string),
    events: std.ArrayListUnmanaged(string),
    contexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct CreateUserContextParams {
    acceptInsecureCerts: bool,
    proxy: ProxyConfig?,
    unhandledPromptBehavior: UserPromptHandlerConfig?,
    fn validate(): BidiException?;
}

export struct RemoveUserContextParams {
    userContext: string,
    fn validate(): BidiException?;
}

export struct SetClientWindowStateParams {
    clientWindow: string,
    state: ClientWindowState,
    x: i32?,
    y: i32?,
    width: u32?,
    height: u32?,
    fn validate(): BidiException?;
}

export struct SetDownloadBehaviorParams {
    behavior: DownloadBehaviorKind,
    destinationFolder: string,
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export enum ScreenshotFormat {
    Png = 0,
    Jpeg = 1,
    Webp = 2
}

export fn parseScreenshotFormat(mime: string): ScreenshotFormat?;
export fn screenshotFormatMime(f: ScreenshotFormat): string;
export enum ScreenshotOrigin {
    Viewport = 0,
    Document = 1
}

export struct ActivateParams {
    context: string,
    fn validate(): BidiException?;
}

export struct CaptureScreenshotParams {
    context: string,
    origin: ScreenshotOrigin,
    format: ScreenshotFormat,
    quality: f64?,
    clip: ScreenshotClip?,
    fn validate(): BidiException?;
}

export struct CloseContextParams {
    context: string,
    promptUnload: bool,
    fn validate(): BidiException?;
}

export struct CreateContextParams {
    createType: CreateContextType,
    referenceContext: string,
    background: bool,
    userContext: string,
    fn validate(): BidiException?;
}

export struct GetTreeParams {
    maxDepth: u32?,
    root: string,
}

export struct HandleUserPromptParams {
    context: string,
    accept: bool,
    userText: string,
    fn validate(): BidiException?;
}

export struct LocateNodesParams {
    context: string,
    locator: NodeLocator,
    maxNodeCount: usize?,
    serializationOptions: SerializationOptions,
    startNodeSharedIds: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct NavigateParams {
    context: string,
    url: string,
    wait: ReadinessState,
    fn validate(): BidiException?;
}

export struct PrintParams {
    context: string,
    options: PrintOptions,
    fn validate(): BidiException?;
}

export struct ReloadParams {
    context: string,
    ignoreCache: bool,
    wait: ReadinessState,
    fn validate(): BidiException?;
}

export struct SetViewportParams {
    context: string,
    userContexts: std.ArrayListUnmanaged(string),
    viewport: BidiViewport?,
    devicePixelRatio: f64?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct TraverseHistoryParams {
    context: string,
    delta: i32,
    fn validate(): BidiException?;
}

export struct ScriptTarget {
    isRealm: bool,
    realmId: string,
    contextId: string,
    sandbox: string,
    fn validate(): BidiException?;
}

export struct EvaluateParams {
    expression: string,
    target: ScriptTarget,
    awaitPromise: bool,
    resultOwnership: ResultOwnership,
    serializationOptions: SerializationOptions,
    userActivation: bool,
    fn validate(): BidiException?;
}

export struct CallFunctionParams {
    functionDeclaration: string,
    target: ScriptTarget,
    awaitPromise: bool,
    resultOwnership: ResultOwnership,
    serializationOptions: SerializationOptions,
    userActivation: bool,
    argCount: usize,
    fn validate(): BidiException?;
}

export struct AddPreloadScriptParams {
    functionDeclaration: string,
    sandbox: string,
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct RemovePreloadScriptParams {
    scriptId: string,
    fn validate(): BidiException?;
}

export struct DisownParams {
    target: ScriptTarget,
    handles: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct GetRealmsParams {
    context: string,
    realmType: RealmType?,
}

export enum EvaluateResultKind {
    Success = 0,
    Exception = 1
}

export struct EvaluateResultSummary {
    kind: EvaluateResultKind,
    realmId: string,
    resultJson: string,
    exceptionText: string,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export enum ContinueAuthAction {
    ProvideCredentials = 0,
    Default = 1,
    Cancel = 2
}

export fn parseContinueAuthAction(raw: string): ContinueAuthAction?;
export struct AddInterceptParams {
    onBeforeRequestSent: bool,
    onResponseStarted: bool,
    onAuthRequired: bool,
    contexts: std.ArrayListUnmanaged(string),
    urlPatterns: std.ArrayListUnmanaged(BidiUrlPattern),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct RemoveInterceptParams {
    interceptId: string,
    fn validate(): BidiException?;
}

export struct ContinueRequestParams {
    requestId: string,
    url: string,
    method: string,
    body: string,
    headers: std.ArrayListUnmanaged(NetworkHeader),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct ContinueResponseParams {
    requestId: string,
    statusCode: u16?,
    reasonPhrase: string,
    headers: std.ArrayListUnmanaged(NetworkHeader),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct ContinueWithAuthParams {
    requestId: string,
    action: ContinueAuthAction,
    username: string,
    password: string,
    fn validate(): BidiException?;
}

export struct FailRequestParams {
    requestId: string,
    fn validate(): BidiException?;
}

export struct ProvideResponseParams {
    requestId: string,
    statusCode: u16,
    reasonPhrase: string,
    body: string,
    headers: std.ArrayListUnmanaged(NetworkHeader),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct AddDataCollectorParams {
    collectRequest: bool,
    collectResponse: bool,
    maxEncodedDataSize: usize,
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct GetNetworkDataParams {
    requestId: string,
    isResponse: bool,
    collectorId: string,
    disown: bool,
    fn validate(): BidiException?;
}

export struct SetCacheBehaviorParams {
    cacheBehavior: CacheBehavior,
    contexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export struct SetExtraHeadersParams {
    headers: std.ArrayListUnmanaged(NetworkHeader),
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct SetFilesParams {
    context: string,
    elementSharedId: string,
    files: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct ReleaseActionsParams {
    context: string,
    fn validate(): BidiException?;
}

export struct StorageCookieQueryParams {
    filter: CookieFilter,
    contextId: string,
    userContextId: string,
    sourceOrigin: string,
    fn validate(): BidiException?;
}

export struct StorageSetCookieParams {
    cookie: BidiCookie,
    contextId: string,
    userContextId: string,
    sourceOrigin: string,
    fn validate(): BidiException?;
}

export struct SetGeolocationParams {
    coordinates: GeolocationOverride?,
    simulatePositionUnavailable: bool,
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct SetTouchOverrideParams {
    maxTouchPoints: u32?,
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct SetForcedColorsParams {
    theme: ForcedColorsTheme,
    contexts: std.ArrayListUnmanaged(string),
    userContexts: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(): BidiException?;
}

export struct SetPermissionParams {
    permissionName: string,
    state: PermissionState,
    origin: string,
    userContext: string,
    fn validate(): BidiException?;
}

export struct SimulateAdapterParams {
    context: string,
    state: BluetoothAdapterState,
    fn validate(): BidiException?;
}

export struct InstallExtensionParams {
    kind: ExtensionInstallKind,
    source: string,
    fn validate(): BidiException?;
}

export struct UninstallExtensionParams {
    extensionId: string,
    fn validate(): BidiException?;
}

export struct GattCharProperties {
    broadcast: bool,
    read: bool,
    writeWithoutResponse: bool,
    write: bool,
    notify: bool,
    indicate: bool,
    authenticatedSignedWrites: bool,
    extendedProperties: bool,
}

export struct SimulatedGattDescriptor {
    peripheralAddress: string,
    serviceUuid: string,
    characteristicUuid: string,
    descriptorUuid: string,
    value: &[]u8,
    removed: bool,
}

export struct SimulatedGattCharacteristic {
    peripheralAddress: string,
    serviceUuid: string,
    characteristicUuid: string,
    properties: GattCharProperties,
    value: &[]u8,
    removed: bool,
}

export struct SimulatedGattService {
    peripheralAddress: string,
    serviceUuid: string,
    removed: bool,
}

export struct DeviceSelectionPrompt {
    promptId: string,
    contextId: string,
    deviceIds: std.ArrayListUnmanaged(string),
    handled: bool,
    accepted: bool,
    selectedDeviceId: string,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasDevice(devId: string): bool;
}

export struct GattResponseRecord {
    peripheralAddress: string,
    operationType: string,
    statusCode: u16,
    data: &[]u8,
}

export struct BluetoothGattSimulator {
    services: std.ArrayListUnmanaged(SimulatedGattService),
    characteristics: std.ArrayListUnmanaged(SimulatedGattCharacteristic),
    descriptors: std.ArrayListUnmanaged(SimulatedGattDescriptor),
    prompts: std.ArrayListUnmanaged(DeviceSelectionPrompt),
    responses: std.ArrayListUnmanaged(GattResponseRecord),
    fn init(): BluetoothGattSimulator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addService(_: auto, alloc: std.mem.Allocator, addr: string, svcUuid: string): !void;
    fn removeService(_: auto, addr: string, svcUuid: string): bool;
    fn addCharacteristic(_: auto, alloc: std.mem.Allocator, addr: string, svcUuid: string, charUuid: string, props: GattCharProperties): !void;
    fn addDescriptor(_: auto, alloc: std.mem.Allocator, addr: string, svcUuid: string, charUuid: string, descUuid: string): !void;
    fn openDevicePrompt(_: auto, alloc: std.mem.Allocator, promptId: string, contextId: string, devices: &[]string): !void;
    fn handleDevicePrompt(_: auto, promptId: string, accept: bool, deviceId: string): BidiException?;
    fn recordGattResponse(_: auto, alloc: std.mem.Allocator, addr: string, opType: string, code: u16, data: &[]u8): !void;
    fn activeServiceCount(addr: string): usize;
    fn activeCharacteristicCount(addr: string, svcUuid: string): usize;
}

export enum NetworkBodyType {
    Request = 0,
    Response = 1
}

export struct StoredNetworkBody {
    requestId: string,
    bodyType: NetworkBodyType,
    collectorId: string,
    isBase64: bool,
    data: []u8,
    disowned: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export struct CollectorQuotaState {
    collectorId: string,
    maxBytes: usize,
    usedBytes: usize,
    collectRequest: bool,
    collectResponse: bool,
    removed: bool,
}

export struct NetworkDataStore {
    collectors: std.ArrayListUnmanaged(CollectorQuotaState),
    bodies: std.ArrayListUnmanaged(StoredNetworkBody),
    evictedCount: u64,
    fn init(): NetworkDataStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerCollector(_: auto, alloc: std.mem.Allocator, collectorId: string, maxBytes: usize, collectRequest: bool, collectResponse: bool): !void;
    fn findCollectorIndex(collectorId: string): usize?;
    fn storeBody(_: auto, alloc: std.mem.Allocator, collectorId: string, requestId: string, bodyType: NetworkBodyType, payload: &[]u8, isBase64: bool): !bool;
    fn getData(_: auto, requestId: string, bodyType: NetworkBodyType, collectorId: string, disown: bool): (&[]u8)?;
    fn disownData(_: auto, collectorId: string, requestId: string, bodyType: NetworkBodyType): BidiException?;
    fn removeCollector(_: auto, collectorId: string): BidiException?;
}

export struct ScriptMessageEvent {
    channel: string,
    dataJson: string,
    realmId: string,
    contextId: string,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export struct ChannelProxyEntry {
    channelId: string,
    bindingName: string,
    realmId: string,
    contextId: string,
    ownership: ResultOwnership,
    serialization: SerializationOptions,
    messageCount: u64,
}

export struct ChannelProxyManager {
    bindings: std.ArrayListUnmanaged(ChannelProxyEntry),
    emittedMessages: std.ArrayListUnmanaged(ScriptMessageEvent),
    fn init(): ChannelProxyManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerChannel(_: auto, alloc: std.mem.Allocator, channelId: string, bindingName: string, realmId: string, contextId: string, ownership: ResultOwnership): !void;
    fn onCdpBindingCalled(_: auto, alloc: std.mem.Allocator, bindingName: string, payloadJson: string): !bool;
    fn totalMessagesSent(): usize;
}

export struct SandboxWorldRecord {
    frameId: string,
    sandboxName: string,
    executionContextId: i64,
    realmId: string,
    active: bool,
}

export struct SandboxWorldStorage {
    worlds: std.ArrayListUnmanaged(SandboxWorldRecord),
    fn init(): SandboxWorldStorage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerSandbox(_: auto, alloc: std.mem.Allocator, frameId: string, sandboxName: string, execCtxId: i64, realmId: string): !void;
    fn findSandbox(frameId: string, sandboxName: string): SandboxWorldRecord?;
    fn invalidateFrame(_: auto, frameId: string): usize;
}

export struct WorkerOwnerLink {
    workerRealmId: string,
    ownerRealmId: string,
    workerUrl: string,
}

export struct MapperOptions {
    acceptInsecureCerts: bool,
    defaultViewport: BidiViewport?,
    networkDomainEnabled: bool,
    debugLogEnabled: bool,
}

export fn parseJsonRpcId(rawJson: string): u64?;
export fn parseJsonRpcStringField(rawJson: string, fieldName: string): string?;
export fn parseBidiCommandJson(rawJson: string): BidiCommand?;
export struct TransportCounters {
    messagesSent: u64,
    messagesReceived: u64,
    bytesSent: u64,
    bytesReceived: u64,
    parseErrors: u64,
}

export struct MemoryBidiTransport {
    inbound: std.ArrayListUnmanaged([]u8),
    outbound: std.ArrayListUnmanaged([]u8),
    counters: TransportCounters,
    closed: bool,
    fn init(): MemoryBidiTransport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn sendMessage(_: auto, alloc: std.mem.Allocator, payload: string): !bool;
    fn receiveMessage(_: auto, alloc: std.mem.Allocator, payload: string): !bool;
    fn popInbound(_: auto): ([]u8)?;
    fn popOutbound(_: auto): ([]u8)?;
    fn close(_: auto);
}

export enum CdpEventCategory {
    TargetLifecycle = 0,
    PageNavigation = 1,
    PageDialog = 2,
    PageDownload = 3,
    RuntimeRealm = 4,
    RuntimeConsole = 5,
    NetworkLifecycle = 6,
    FetchIntercept = 7,
    LogEntry = 8,
    BluetoothEmulation = 9,
    Unknown = 10
}

export fn classifyCdpEvent(cdpMethod: string): CdpEventCategory;
export fn mapCdpEventToBidiEvent(cdpMethod: string): string?;
export struct CdpEventMetrics {
    totalEvents: u64,
    translatedEvents: u64,
    ignoredEvents: u64,
    categoryCounts: [11]u64,
    fn init(): CdpEventMetrics;
    fn record(_: auto, cdpMethod: string);
}

export fn findKeyByCode(code: string): KeyDefinition?;
export fn findKeyByChar(chStr: string): KeyDefinition?;
export fn isNumpadCode(code: string): bool;
export fn resolveKeyText(def: KeyDefinition, shiftActive: bool): string;
export fn appendJsonQuoted(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;
export fn formatContextLifecycleEventJson(alloc: std.mem.Allocator, contextId: string, url: string, parentId: string, userContextId: string, clientWindowId: string): ![]u8;
export fn formatNavigationInfoJson(alloc: std.mem.Allocator, contextId: string, navigationId: string, url: string, timestampMs: u64): ![]u8;
export fn formatUserPromptOpenedJson(alloc: std.mem.Allocator, contextId: string, promptType: string, message: string, handler: string, defaultValue: string): ![]u8;
export fn formatUserPromptClosedJson(alloc: std.mem.Allocator, contextId: string, promptType: string, accepted: bool, userText: string): ![]u8;
export fn formatRealmCreatedJson(alloc: std.mem.Allocator, realmId: string, origin: string, realmType: RealmType, contextId: string, sandbox: string): ![]u8;
export fn formatRealmDestroyedJson(alloc: std.mem.Allocator, realmId: string): ![]u8;
export fn formatLogEntryAddedJson(alloc: std.mem.Allocator, entryType: string, level: BidiLogLevel, method: string, text: string, realmId: string, contextId: string, timestampMs: u64): ![]u8;
export fn formatNetworkFetchErrorJson(alloc: std.mem.Allocator, contextId: string, requestId: string, url: string, errorText: string, timestampMs: u64): ![]u8;
export fn formatFileDialogOpenedJson(alloc: std.mem.Allocator, contextId: string, multiple: bool, sharedId: string): ![]u8;
export fn parseSetCookieHeader(header: string, defaultDomain: string): BidiCookie?;
export fn formatSetCookieHeader(alloc: std.mem.Allocator, c: BidiCookie): ![]u8;
export fn encodeBasicAuthHeader(alloc: std.mem.Allocator, username: string, password: string): ![]u8;
export fn isValidHttpHeaderName(name: string): bool;
export fn isValidHttpHeaderValue(val: string): bool;
export fn isTextualMimeType(mime: string): bool;
export struct LocalValueArg {
    valueType: BidiValueType,
    stringVal: string,
    numberVal: f64,
    boolVal: bool,
    specialNumber: string,
    regexPattern: string,
    regexFlags: string,
    handle: string,
    sharedId: string,
    fn toJsExpression(alloc: std.mem.Allocator): ![]u8;
}

export struct CdpRemoteObject {
    cdpType: string,
    subtype: string,
    valueStr: string,
    numberVal: f64,
    boolVal: bool,
    unserializableValue: string,
    objectId: string,
    description: string,
}

export fn cdpRemoteObjectToBidi(obj: CdpRemoteObject, handle: string, sharedId: string): RemoteValue;
export fn formatStackTraceJson(alloc: std.mem.Allocator, frames: &[]JsStackFrame): ![]u8;
export struct CdpTranslationResult {
    commandsQueued: usize,
    firstCdpId: u64,
    lastCdpId: u64,
}

export struct BidiCdpTranslator {
    conn: &mut CdpConnection,
    fn init(conn: &mut CdpConnection): BidiCdpTranslator;
    fn translateNavigate(_: auto, alloc: std.mem.Allocator, sessionId: string, frameId: string, url: string): !CdpTranslationResult;
    fn translateReload(_: auto, alloc: std.mem.Allocator, sessionId: string, ignoreCache: bool): !CdpTranslationResult;
    fn translateActivate(_: auto, alloc: std.mem.Allocator, sessionId: string): !CdpTranslationResult;
    fn translateSetViewport(_: auto, alloc: std.mem.Allocator, sessionId: string, vpOpt: BidiViewport?): !CdpTranslationResult;
    fn translatePrint(_: auto, alloc: std.mem.Allocator, sessionId: string, opts: PrintOptions): !CdpTranslationResult;
    fn translateHandleUserPrompt(_: auto, alloc: std.mem.Allocator, sessionId: string, accept: bool, userText: string): !CdpTranslationResult;
    fn translateCreateContext(_: auto, alloc: std.mem.Allocator, userContextId: string, background: bool): !CdpTranslationResult;
    fn translateCloseContext(_: auto, alloc: std.mem.Allocator, targetId: string, sessionId: string, promptUnload: bool): !CdpTranslationResult;
    fn translateEvaluate(_: auto, alloc: std.mem.Allocator, sessionId: string, execCtxId: i64, expr: string, awaitPromise: bool, userGesture: bool): !CdpTranslationResult;
    fn translateDisown(_: auto, alloc: std.mem.Allocator, sessionId: string, objectIds: &[]string): !CdpTranslationResult;
    fn translateProvideResponse(_: auto, alloc: std.mem.Allocator, sessionId: string, fetchId: string, statusCode: u16, reasonPhrase: string, headers: &[]NetworkHeader, body: &[]u8): !CdpTranslationResult;
    fn translateSetCacheBehavior(_: auto, alloc: std.mem.Allocator, sessionId: string, behavior: CacheBehavior): !CdpTranslationResult;
    fn translateSetCookie(_: auto, alloc: std.mem.Allocator, cookie: BidiCookie): !CdpTranslationResult;
    fn translateSetGeolocation(_: auto, alloc: std.mem.Allocator, sessionId: string, geoOpt: GeolocationOverride?): !CdpTranslationResult;
    fn translateCreateUserContext(_: auto, alloc: std.mem.Allocator, proxyServer: string): !CdpTranslationResult;
    fn translateRemoveUserContext(_: auto, alloc: std.mem.Allocator, browserContextId: string): !CdpTranslationResult;
    fn translateBrowserClose(_: auto, alloc: std.mem.Allocator): !CdpTranslationResult;
}

export struct CdpFrameInfo {
    id: string,
    parentId: string,
    loaderId: string,
    name: string,
    url: string,
    securityOrigin: string,
    mimeType: string,
}

export fn parseCdpFrameInfo(json: string): CdpFrameInfo;
export struct CdpTargetInfoDecoded {
    targetId: string,
    kind: CdpTargetKind,
    title: string,
    url: string,
    browserContextId: string,
    openerId: string,
}

export fn parseCdpTargetInfo(json: string): CdpTargetInfoDecoded;
export struct CdpExecContextInfo {
    id: i64,
    origin: string,
    name: string,
    uniqueId: string,
    frameId: string,
    isDefault: bool,
}

export fn parseCdpExecContextInfo(json: string): CdpExecContextInfo;
export fn parseCdpCookieJson(json: string, userContextId: string): BidiCookie;
export struct CdpLayoutMetrics {
    pageX: f64,
    pageY: f64,
    clientWidth: f64,
    clientHeight: f64,
    scale: f64,
}

export fn mapCdpErrorToBidi(cdpCode: i32, cdpMessage: string): BidiException;
export struct ScopedExtraHeaders {
    scopeKey: string,
    headers: std.ArrayListUnmanaged(NetworkHeader),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export struct ExtraHeadersRegistry {
    scopes: std.ArrayListUnmanaged(ScopedExtraHeaders),
    fn init(): ExtraHeadersRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setHeaders(_: auto, alloc: std.mem.Allocator, scopeKey: string, headers: &[]NetworkHeader): !BidiException?;
    fn resolveMerged(alloc: std.mem.Allocator, ctxKey: string, ucKey: string): !HeaderBag;
    fn findScope(scopeKey: string): ScopedExtraHeaders?;
}

export struct RedirectHop {
    requestId: string,
    fromUrl: string,
    toUrl: string,
    statusCode: u16,
}

export struct RedirectChainTracker {
    hops: std.ArrayListUnmanaged(RedirectHop),
    fn init(): RedirectChainTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordRedirect(_: auto, alloc: std.mem.Allocator, requestId: string, fromUrl: string, toUrl: string, status: u16): !void;
    fn redirectCountFor(requestId: string): u32;
    fn finalUrlFor(requestId: string): string?;
}

export fn buildCdpContinueWithAuthParams(alloc: std.mem.Allocator, fetchId: string, responseAction: string, username: string, password: string): ![]u8;
export struct DomAttribute {
    name: string,
    value: string,
}

export struct DomNodeProperties {
    sharedId: string,
    nodeType: u16,
    localName: string,
    namespaceUri: string,
    nodeValue: string,
    childNodeCount: u32,
    shadowMode: ShadowTreeMode,
    attributes: std.ArrayListUnmanaged(DomAttribute),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addAttr(_: auto, alloc: std.mem.Allocator, name: string, value: string): !void;
    fn getAttr(name: string): string?;
    fn formatBidiNodeJson(alloc: std.mem.Allocator): ![]u8;
}

export struct AxTreeNode {
    nodeId: string,
    sharedId: string,
    role: string,
    name: string,
    description: string,
    ignored: bool,
    disabled: bool,
    focused: bool,
}

export fn queryAccessibilityTree(alloc: std.mem.Allocator, nodes: &[]AxTreeNode, roleFilter: string, nameFilter: string, maxCount: usize): !std.ArrayListUnmanaged(string);
export struct BrandVersion {
    brand: string,
    version: string,
}

export struct ClientHintsMetadata {
    brands: std.ArrayListUnmanaged(BrandVersion),
    platform: string,
    platformVersion: string,
    architecture: string,
    model: string,
    mobile: bool,
    bitness: string,
    wow64: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addBrand(_: auto, alloc: std.mem.Allocator, brand: string, version: string): !void;
    fn formatCdpJson(alloc: std.mem.Allocator): ![]u8;
}

export struct NetworkConditionsProfile {
    offline: bool,
    latencyMs: f64,
    downloadBytesPerSec: f64,
    uploadBytesPerSec: f64,
    fn offlinePreset(): NetworkConditionsProfile;
    fn slow3GPreset(): NetworkConditionsProfile;
    fn fast3GPreset(): NetworkConditionsProfile;
    fn formatCdpJson(alloc: std.mem.Allocator): ![]u8;
}

export struct ScreenAreaOverride {
    width: u32,
    height: u32,
}

export enum CddlFieldType {
    Text = 0,
    UInt = 1,
    Int = 2,
    Bool = 3,
    Array = 4,
    Object = 5,
    Any = 6
}

export struct CddlFieldRule {
    name: string,
    fieldType: CddlFieldType,
    required: bool,
    minLen: usize,
    maxLen: usize,
    minInt: i64,
    maxInt: i64,
    checkIntRange: bool,
}

export struct CddlValidationOutcome {
    valid: bool,
    failedField: string,
    reason: string,
    fn toBidiException(): BidiException?;
}

export struct CddlCommandSchema {
    method: string,
    fields: std.ArrayListUnmanaged(CddlFieldRule),
    fn init(method: string): CddlCommandSchema;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn requireText(_: auto, alloc: std.mem.Allocator, name: string, minLen: usize): !void;
    fn optionalText(_: auto, alloc: std.mem.Allocator, name: string): !void;
    fn requireUInt(_: auto, alloc: std.mem.Allocator, name: string): !void;
    fn requireBool(_: auto, alloc: std.mem.Allocator, name: string): !void;
    fn requireArray(_: auto, alloc: std.mem.Allocator, name: string): !void;
    fn validateJson(paramsJson: string): CddlValidationOutcome;
}

export fn jsonHasKey(json: string, key: string): bool;
export struct CddlSchemaRegistry {
    schemas: std.ArrayListUnmanaged(CddlCommandSchema),
    fn initDefaults(alloc: std.mem.Allocator): !CddlSchemaRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validate(method: string, paramsJson: string): CddlValidationOutcome;
}

export enum PreloadingStatus {
    Pending = 0,
    Ready = 1,
    Success = 2,
    Failure = 3
}

export fn preloadingStatusStr(s: PreloadingStatus): string;
export struct PrefetchRecord {
    contextId: string,
    url: string,
    status: PreloadingStatus,
    updatedAtMs: u64,
}

export struct SpeculationProcessor {
    prefetches: std.ArrayListUnmanaged(PrefetchRecord),
    fn init(): SpeculationProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn updateStatus(_: auto, alloc: std.mem.Allocator, contextId: string, url: string, status: PreloadingStatus, nowMs: u64): !void;
    fn getStatus(contextId: string, url: string): PreloadingStatus?;
}

export struct DigitalCredentialRecord {
    protocol: string,
    dataJson: string,
    origin: string,
}

export struct DigitalCredentialsProcessor {
    credentials: std.ArrayListUnmanaged(DigitalCredentialRecord),
    dialogOpen: bool,
    fn init(): DigitalCredentialsProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerCredential(_: auto, alloc: std.mem.Allocator, protocol: string, origin: string, dataJson: string): !void;
    fn findForProtocol(protocol: string, origin: string): DigitalCredentialRecord?;
}

export struct AutofillCreditCard {
    number: string,
    name: string,
    expiryMonth: string,
    expiryYear: string,
    cvc: string,
}

export struct AutofillProcessor {
    addresses: std.ArrayListUnmanaged(AutofillAddress),
    cards: std.ArrayListUnmanaged(AutofillCreditCard),
    triggerCount: u64,
    fn init(): AutofillProcessor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setAddresses(_: auto, alloc: std.mem.Allocator, addrs: &[]AutofillAddress): !void;
    fn triggerCardFill(_: auto, alloc: std.mem.Allocator, card: AutofillCreditCard): !BidiException?;
}

export struct PaperSizeCm {
    widthCm: f64,
    heightCm: f64,
}

export struct PageRangeSpan {
    startPage: u32,
    endPage: u32,
}

export fn parsePageRanges(alloc: std.mem.Allocator, raw: string, totalPages: u32): !std.ArrayListUnmanaged(PageRangeSpan)?;
export fn intersectClipWithBounds(clip: ScreenshotClip, boundsW: f64, boundsH: f64): ScreenshotClip?;
export fn bidiQualityToCdpQuality(qOpt: f64?): u8;
export fn remoteValueToConsoleText(alloc: std.mem.Allocator, v: RemoteValue): ![]u8;
export fn formatConsoleArgs(alloc: std.mem.Allocator, args: &[]RemoteValue): ![]u8;
export struct ConsoleCounter {
    label: string,
    value: u64,
}

export struct ConsoleTimer {
    label: string,
    startTimeMs: u64,
    active: bool,
}

export struct ConsoleStateTracker {
    counters: std.ArrayListUnmanaged(ConsoleCounter),
    timers: std.ArrayListUnmanaged(ConsoleTimer),
    fn init(): ConsoleStateTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn count(_: auto, alloc: std.mem.Allocator, label: string): !u64;
    fn timeStart(_: auto, alloc: std.mem.Allocator, label: string, nowMs: u64): !void;
    fn timeEnd(_: auto, label: string, nowMs: u64): u64?;
}

export struct CapabilityRequest {
    browserName: string,
    browserVersion: string,
    platformName: string,
    acceptInsecureCerts: bool?,
    webSocketUrl: bool?,
}

export struct HostBrowserCapabilities {
    browserName: string,
    browserVersion: string,
    platformName: string,
    userAgent: string,
    setWindowRect: bool,
}

export struct NegotiatedCapabilities {
    matched: bool,
    browserName: string,
    browserVersion: string,
    platformName: string,
    acceptInsecureCerts: bool,
    userAgent: string,
    failReason: string,
}

export fn matchesCapabilityRequest(req: CapabilityRequest, host: HostBrowserCapabilities): bool;
export fn negotiateSessionCapabilities(alwaysMatch: CapabilityRequest, firstMatchList: &[]CapabilityRequest, host: HostBrowserCapabilities): NegotiatedCapabilities;
export struct CdpTargetAttachedEvent {
    sessionId: string,
    targetId: string,
    targetType: string,
    url: string,
    browserContextId: string,
    waitingForDebugger: bool,
}

export struct CdpTargetDetachedEvent {
    sessionId: string,
    targetId: string,
}

export struct CdpFrameAttachedEvent {
    frameId: string,
    parentFrameId: string,
}

export struct CdpFrameDetachedEvent {
    frameId: string,
    reason: string,
    fn isSwap(): bool;
}

export struct CdpFrameNavigatedEvent {
    frameId: string,
    parentId: string,
    loaderId: string,
    url: string,
    securityOrigin: string,
    navigationType: string,
}

export struct CdpLifecycleEvent {
    frameId: string,
    loaderId: string,
    name: string,
    timestampSec: f64,
    fn isDomContentLoaded(): bool;
    fn isLoad(): bool;
    fn timestampMs(): u64;
}

export struct CdpDialogOpeningEvent {
    url: string,
    message: string,
    dialogType: string,
    hasBrowserHandler: bool,
    defaultPrompt: string,
}

export struct CdpDialogClosedEvent {
    result: bool,
    userInput: string,
}

export struct CdpDownloadWillBeginEvent {
    frameId: string,
    guid: string,
    url: string,
    suggestedFilename: string,
}

export struct CdpDownloadProgressEvent {
    guid: string,
    totalBytes: f64,
    receivedBytes: f64,
    state: string,
    filePath: string,
    fn isCompleted(): bool;
    fn isCanceled(): bool;
}

export struct CdpExecContextCreatedEvent {
    id: i64,
    origin: string,
    name: string,
    uniqueId: string,
    frameId: string,
    isDefault: bool,
}

export struct CdpExecContextDestroyedEvent {
    executionContextId: i64,
    executionContextUniqueId: string,
}

export struct CdpConsoleApiCalledEvent {
    consoleType: string,
    executionContextId: i64,
    timestampMs: f64,
    formattedText: string,
}

export struct CdpExceptionThrownEvent {
    timestampMs: f64,
    exceptionId: i64,
    text: string,
    lineNumber: u32,
    columnNumber: u32,
    executionContextId: i64,
}

export struct CdpRequestWillBeSentEvent {
    requestId: string,
    loaderId: string,
    documentUrl: string,
    url: string,
    method: string,
    frameId: string,
    resourceType: string,
    hasRedirectResponse: bool,
    redirectStatus: u16,
    timestampSec: f64,
    wallTimeSec: f64,
}

export struct CdpResponseReceivedEvent {
    requestId: string,
    loaderId: string,
    frameId: string,
    url: string,
    status: u16,
    statusText: string,
    mimeType: string,
    protocol: string,
    fromDiskCache: bool,
    fromServiceWorker: bool,
    encodedDataLength: f64,
}

export struct CdpLoadingFinishedEvent {
    requestId: string,
    timestampSec: f64,
    encodedDataLength: f64,
}

export struct CdpLoadingFailedEvent {
    requestId: string,
    timestampSec: f64,
    resourceType: string,
    errorText: string,
    canceled: bool,
    blockedReason: string,
}

export struct CdpFetchRequestPausedEvent {
    fetchId: string,
    networkId: string,
    frameId: string,
    url: string,
    method: string,
    responseStatusCode: u16?,
    responseStatusText: string,
    fn isResponseStage(): bool;
}

export struct CdpFetchAuthRequiredEvent {
    fetchId: string,
    networkId: string,
    frameId: string,
    url: string,
    scheme: string,
    realm: string,
    source: string,
}

export fn formatCdpRequestSummaryJson(alloc: std.mem.Allocator, ev: CdpRequestWillBeSentEvent): ![]u8;
export fn formatCdpTargetAttachedJson(alloc: std.mem.Allocator, ev: CdpTargetAttachedEvent): ![]u8;
export fn buildSessionStatusResult(alloc: std.mem.Allocator, ready: bool, message: string): ![]u8;
export fn buildSessionNewResult(alloc: std.mem.Allocator, sessionId: string, browserName: string, browserVersion: string, platformName: string, acceptInsecureCerts: bool): ![]u8;
export fn buildSubscribeResult(alloc: std.mem.Allocator, subscriptionId: string): ![]u8;
export fn buildCreateContextResult(alloc: std.mem.Allocator, contextId: string): ![]u8;
export fn buildNavigateResult(alloc: std.mem.Allocator, navigationId: string, url: string): ![]u8;
export fn buildBase64DataResult(alloc: std.mem.Allocator, base64Data: string): ![]u8;
export fn buildGetUserContextsResult(alloc: std.mem.Allocator, contexts: &[]UserContextInfo): ![]u8;
export fn buildGetClientWindowsResult(alloc: std.mem.Allocator, windows: &[]ClientWindowInfo): ![]u8;
export fn buildGetRealmsResult(alloc: std.mem.Allocator, realms: &[]RealmInfo): ![]u8;
export fn buildAddPreloadScriptResult(alloc: std.mem.Allocator, scriptId: string): ![]u8;
export fn buildAddInterceptResult(alloc: std.mem.Allocator, interceptId: string): ![]u8;
export fn buildAddDataCollectorResult(alloc: std.mem.Allocator, collectorId: string): ![]u8;
export fn buildGetCookiesResult(alloc: std.mem.Allocator, cookies: &[]BidiCookie, userContextId: string): ![]u8;
export fn buildInstallExtensionResult(alloc: std.mem.Allocator, extId: string): ![]u8;
export fn wildcardMatch(pattern: string, text: string, caseInsensitive: bool): bool;
export fn escapeUrlPatternChars(alloc: std.mem.Allocator, input: string): ![]u8;
export fn unescapeUrlPatternChars(alloc: std.mem.Allocator, input: string): ![]u8;
export struct CompiledUrlPattern {
    protocol: string,
    hostname: string,
    port: string,
    pathname: string,
    search: string,
    fn fromStringPattern(raw: string): CompiledUrlPattern;
    fn matchesUrl(url: string): bool;
}

export struct UrlPatternMatcherSet {
    patterns: std.ArrayListUnmanaged(CompiledUrlPattern),
    fn init(): UrlPatternMatcherSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, pat: CompiledUrlPattern): !void;
    fn matchesAny(url: string): bool;
}

export enum DocumentPhase {
    InitialEmpty = 0,
    Provisional = 1,
    Committed = 2,
    DomContentLoaded = 3,
    Complete = 4,
    Detached = 5
}

export fn phaseSatisfiesReadiness(phase: DocumentPhase, wait: ReadinessState): bool;
export struct FrameLifecycleState {
    frameId: string,
    parentFrameId: string,
    targetId: string,
    sessionId: string,
    currentLoaderId: string,
    currentUrl: string,
    securityOrigin: string,
    defaultRealmId: string,
    phase: DocumentPhase,
    navigationCount: u64,
    swapCount: u32,
}

export struct FrameLifecycleRegistry {
    frames: std.ArrayListUnmanaged(FrameLifecycleState),
    fn init(): FrameLifecycleRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerFrame(_: auto, alloc: std.mem.Allocator, frame: FrameLifecycleState): !void;
    fn findIndex(frameId: string): usize?;
    fn onProvisionalNavigation(_: auto, frameId: string, loaderId: string, url: string): bool;
    fn onFrameCommitted(_: auto, frameId: string, loaderId: string, url: string, origin: string): bool;
    fn onDomContentLoaded(_: auto, frameId: string, loaderId: string): bool;
    fn onLoadComplete(_: auto, frameId: string, loaderId: string): bool;
    fn onOopifTargetSwap(_: auto, frameId: string, newTargetId: string, newSessionId: string): bool;
    fn onFrameDetached(_: auto, frameId: string): bool;
    fn getFrame(frameId: string): FrameLifecycleState?;
    fn isReady(frameId: string, wait: ReadinessState): bool;
}

export fn pointerButtonToCdpName(button: u8): string;
export fn pointerButtonToCdpMask(button: u8): u8;
export struct ClickStreakTracker {
    lastClickTimeMs: u64,
    lastX: f64,
    lastY: f64,
    lastButton: u8,
    currentCount: u32,
    maxIntervalMs: u64,
    maxRadiusPx: f64,
    fn init(): ClickStreakTracker;
    fn recordPress(_: auto, button: u8, x: f64, y: f64, nowMs: u64): u32;
    fn reset(_: auto);
}

export struct FileInputTarget {
    sharedId: string,
    isFileInput: bool,
    multiple: bool,
    disabled: bool,
}

export fn validateSetFiles(target: FileInputTarget, filePaths: &[]string): BidiException?;
export struct FileDialogRecord {
    contextId: string,
    elementSharedId: string,
    multiple: bool,
    timestampMs: u64,
}

export struct FileDialogTracker {
    dialogs: std.ArrayListUnmanaged(FileDialogRecord),
    fn init(): FileDialogTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordOpened(_: auto, alloc: std.mem.Allocator, contextId: string, sharedId: string, multiple: bool, nowMs: u64): !void;
    fn latestForContext(contextId: string): FileDialogRecord?;
}

export struct StoragePartitionKey {
    userContext: string,
    sourceOrigin: string,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export fn extractOriginFromUrl(alloc: std.mem.Allocator, url: string): ![]u8;
export fn resolveStoragePartition(contextId: string, contextUserContext: string, contextOrigin: string, explicitUserContext: string, explicitSourceOrigin: string): StoragePartitionKey;
export fn formatCdpStorageGetCookies(alloc: std.mem.Allocator, browserContextId: string): ![]u8;
export fn formatCdpStorageClearCookies(alloc: std.mem.Allocator, browserContextId: string): ![]u8;
export fn formatCdpDeleteCookieParams(alloc: std.mem.Allocator, name: string, domain: string, path: string): ![]u8;
export fn isCookieExpired(c: BidiCookie, nowSec: u64): bool;
export fn cookiePathMatches(cookiePath: string, requestPath: string): bool;
export fn wrapPreloadScriptSource(alloc: std.mem.Allocator, functionDeclaration: string, channelBindingNames: &[]string): ![]u8;
export fn buildCdpAddPreloadParams(alloc: std.mem.Allocator, wrappedSource: string, sandboxName: string, runImmediately: bool): ![]u8;
export fn buildCdpRemovePreloadParams(alloc: std.mem.Allocator, cdpIdentifier: string): ![]u8;
export fn buildCdpCreateIsolatedWorldParams(alloc: std.mem.Allocator, frameId: string, sandboxName: string): ![]u8;
export fn looksLikeFunctionDeclaration(src: string): bool;
export struct NetworkTrafficMetrics {
    totalRequests: u64,
    completedRequests: u64,
    failedRequests: u64,
    cachedRequests: u64,
    interceptedRequests: u64,
    status2xx: u64,
    status3xx: u64,
    status4xx: u64,
    status5xx: u64,
    totalBytesReceived: u64,
    totalDurationMs: f64,
    maxDurationMs: f64,
    fn init(): NetworkTrafficMetrics;
    fn observeRequest(_: auto, req: NetworkRequestFsm);
    fn cacheHitRatio(): f64;
    fn avgDurationMs(): f64;
    fn formatSummaryJson(alloc: std.mem.Allocator): ![]u8;
}

export struct ClientWindowManager {
    windows: std.ArrayListUnmanaged(ClientWindowInfo),
    nextWindowNum: u64,
    fn init(): ClientWindowManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerWindow(_: auto, alloc: std.mem.Allocator, win: ClientWindowInfo): !void;
    fn findIndex(winId: string): usize?;
    fn getWindow(winId: string): ClientWindowInfo?;
    fn activateWindow(_: auto, winId: string): bool;
    fn setWindowState(_: auto, winId: string, state: ClientWindowState, xOpt: i32?, yOpt: i32?, wOpt: u32?, hOpt: u32?): BidiException?;
    fn removeWindow(_: auto, winId: string): bool;
    fn windowCount(): usize;
}

export enum TranscriptDirection {
    BidiRecv = 0,
    BidiSend = 1,
    CdpSend = 2,
    CdpRecv = 3
}

export fn directionStr(d: TranscriptDirection): string;
export struct TranscriptRecord {
    seq: u64,
    timestampMs: u64,
    direction: TranscriptDirection,
    method: string,
    payload: string,
}

export struct SessionTranscriptRecorder {
    records: std.ArrayListUnmanaged(TranscriptRecord),
    maxRecords: usize,
    nextSeq: u64,
    enabled: bool,
    fn init(maxRecords: usize, enabled: bool): SessionTranscriptRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, dir: TranscriptDirection, method: string, payload: string, nowMs: u64): !void;
    fn countByDirection(dir: TranscriptDirection): usize;
    fn exportJsonl(alloc: std.mem.Allocator): ![]u8;
}

export enum NetErrorCategory {
    Dns = 0,
    Connection = 1,
    TlsCertificate = 2,
    Timeout = 3,
    Aborted = 4,
    Blocked = 5,
    Protocol = 6,
    Other = 7
}

export struct NetErrorInfo {
    code: string,
    category: NetErrorCategory,
    isCertificateError: bool,
    isTransient: bool,
    cdpErrorReason: string,
}

export fn classifyChromiumNetError(errText: string): NetErrorInfo;
export fn defaultFailRequestCdpReason(): string;
export struct CdpSendCommandParams {
    method: string,
    paramsJson: string,
    session: string,
    fn validate(): BidiException?;
}

export struct CdpGetSessionParams {
    context: string,
    fn validate(): BidiException?;
}

export struct CdpResolveRealmParams {
    realm: string,
    fn validate(): BidiException?;
}

export struct CdpExtensionProcessor {
    conn: &mut CdpConnection,
    targets: &mut CdpTargetManager,
    realms: &mut RealmStorage,
    fn init(conn: &mut CdpConnection, targets: &mut CdpTargetManager, realms: &mut RealmStorage): CdpExtensionProcessor;
    fn sendCommand(_: auto, alloc: std.mem.Allocator, params: CdpSendCommandParams): !u64;
    fn getSession(contextId: string): string?;
    fn resolveRealm(realmId: string): i64?;
    fn formatCdpEventJson(alloc: std.mem.Allocator, eventName: string, paramsJson: string, sessionId: string): ![]u8;
}

export enum SecurityState {
    Unknown = 0,
    Neutral = 1,
    Insecure = 2,
    Secure = 3,
    Info = 4,
    InsecureBroken = 5
}

export struct CertificateErrorEvent {
    eventId: i64,
    errorType: string,
    requestUrl: string,
    autoContinued: bool,
}

export struct SecurityPolicyManager {
    globalAcceptInsecure: bool,
    userContextIds: std.ArrayListUnmanaged(string),
    userContextFlags: std.ArrayListUnmanaged(bool),
    certErrors: std.ArrayListUnmanaged(CertificateErrorEvent),
    fn init(globalAcceptInsecure: bool): SecurityPolicyManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setForUserContext(_: auto, alloc: std.mem.Allocator, ucId: string, accept: bool): !void;
    fn shouldAcceptInsecure(ucId: string): bool;
    fn onCertificateError(_: auto, alloc: std.mem.Allocator, ucId: string, eventId: i64, errType: string, url: string): !bool;
}

export struct FetchEnablePlan {
    shouldEnable: bool,
    handleAuthRequests: bool,
    patterns: std.ArrayListUnmanaged(CdpFetchPattern),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatCdpParamsJson(alloc: std.mem.Allocator): ![]u8;
}

export fn synthesizeFetchEnablePlan(alloc: std.mem.Allocator, intercepts: &[]NetworkIntercept, contextId: string): !FetchEnablePlan;
export fn resolvePromptHandler(cfg: UserPromptHandlerConfig, promptType: UserPromptType): PromptHandlerAction;
export fn promptHandlerStr(a: PromptHandlerAction): string;
export fn userPromptTypeStr(t: UserPromptType): string;
export struct AutoPromptDecision {
    shouldAutoHandle: bool,
    accept: bool,
}

export fn decideAutoPromptHandling(cfg: UserPromptHandlerConfig, promptType: UserPromptType): AutoPromptDecision;
export fn buildCallFunctionScript(alloc: std.mem.Allocator, functionDeclaration: string, thisArg: LocalValueArg?, args: &[]LocalValueArg): ![]u8;
export fn buildCdpCallFunctionOnParams(alloc: std.mem.Allocator, functionDeclaration: string, execCtxId: i64, awaitPromise: bool, userGesture: bool): ![]u8;
export struct CookieSyncStats {
    parsedCount: usize,
    storedCount: usize,
    rejectedCount: usize,
}

export fn syncResponseSetCookies(alloc: std.mem.Allocator, jar: &mut CookieStorage, setCookieHeaders: &[]string, defaultDomain: string, userContextId: string): !CookieSyncStats;
export fn buildRequestCookieHeader(alloc: std.mem.Allocator, jar: CookieStorage, domain: string, path: string, isSecure: bool, userContextId: string): ![]u8;
export struct BidiMapper {
    server: BidiServer,
    frames: FrameLifecycleRegistry,
    downloads: DownloadTracker,
    windows: ClientWindowManager,
    security: SecurityPolicyManager,
    extraHeaders: ExtraHeadersRegistry,
    networkData: NetworkDataStore,
    gatt: BluetoothGattSimulator,
    channels: ChannelProxyManager,
    sandboxes: SandboxWorldStorage,
    transcript: SessionTranscriptRecorder,
    fn init(alloc: std.mem.Allocator, sessionId: string, acceptInsecureCerts: bool): !BidiMapper;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attachPageTarget(_: auto, alloc: std.mem.Allocator, targetId: string, sessionId: string, parentId: string, userContextId: string, url: string, realmId: string, execCtxId: i64, nowMs: u64): !void;
    fn handleRawJsonCommand(_: auto, alloc: std.mem.Allocator, rawJson: string, nowMs: u64): ![]u8;
    fn navigateContext(_: auto, alloc: std.mem.Allocator, contextId: string, url: string, loaderId: string): !u64?;
    fn setContextViewport(_: auto, alloc: std.mem.Allocator, contextId: string, vp: BidiViewport): !bool;
    fn closePageContext(_: auto, contextId: string): bool;
}

export enum BidiParserMode {
    Strict = 0,
    NoOp = 1
}

export struct ParsedCommandCheck {
    valid: bool,
    domain: string,
    action: string,
    errorCode: ErrorCode,
    errorMessage: string,
}

export struct BidiProtocolParser {
    mode: BidiParserMode,
    registry: CddlSchemaRegistry,
    commandsValidated: u64,
    validationFailures: u64,
    fn init(alloc: std.mem.Allocator, mode: BidiParserMode): !BidiProtocolParser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validateCommand(_: auto, cmd: BidiCommand): ParsedCommandCheck;
}

export struct MockBrowserTab {
    targetId: string,
    sessionId: string,
    url: string,
    title: string,
    closed: bool,
}

export struct MockCdpBrowser {
    tabs: std.ArrayListUnmanaged(MockBrowserTab),
    nextTargetNum: u64,
    commandsHandled: u64,
    fn init(): MockCdpBrowser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn handleCdpCommand(_: auto, alloc: std.mem.Allocator, conn: &mut CdpConnection, cmd: CdpCommandMessage): !void;
    fn processAllSent(_: auto, alloc: std.mem.Allocator, conn: &mut CdpConnection): !usize;
}

export struct BidiWsRoute {
    isSessionEndpoint: bool,
    sessionId: string,
}

export fn parseBidiWsPath(rawPath: string): BidiWsRoute;
export fn formatBidiWebSocketUrl(alloc: std.mem.Allocator, host: string, port: u16, sessionId: string): ![]u8;
export struct BidiWsClient {
    clientId: u64,
    sessionId: string,
    connected: bool,
    lastPingMs: u64,
    lastPongMs: u64,
    messagesSent: u64,
    messagesRecv: u64,
}

export struct BidiWsClientHub {
    clients: std.ArrayListUnmanaged(BidiWsClient),
    nextClientId: u64,
    fn init(): BidiWsClientHub;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn connect(_: auto, alloc: std.mem.Allocator, sessionId: string, nowMs: u64): !u64;
    fn disconnect(_: auto, clientId: u64): bool;
    fn recordPong(_: auto, clientId: u64, nowMs: u64): bool;
    fn activeClientsForSession(sessionId: string): usize;
}

export struct BidiMapperSnapshot {
    sessionId: string,
    sessionActive: bool,
    activeTargets: usize,
    activeContexts: usize,
    activeUserContexts: usize,
    activeSubscriptions: usize,
    activeWindows: usize,
    storedCookies: usize,
    commandsProcessed: u64,
    aclDeniedCount: u64,
    transcriptRecords: usize,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export fn captureMapperSnapshot(mapper: BidiMapper): BidiMapperSnapshot;
export enum BytesValueType {
    String = 0,
    Base64 = 1
}

export fn bytesValueTypeStr(t: BytesValueType): string;
export fn parseBytesValueType(raw: string): BytesValueType?;
export fn parseUserPromptTypeStr(raw: string): u8?;
export enum OrientationNatural {
    Portrait = 0,
    Landscape = 1
}

export fn orientationNaturalStr(n: OrientationNatural): string;
export enum CollectorType {
    Blob = 0
}

export fn isStandardPermissionName(name: string): bool;
export enum GattCharEventType {
    Read = 0,
    Write = 1,
    Subscribe = 2,
    Unsubscribe = 3
}

export fn gattCharEventTypeStr(t: GattCharEventType): string;
export enum GattDescEventType {
    Read = 0,
    Write = 1
}

export fn gattDescEventTypeStr(t: GattDescEventType): string;
export fn isValidPointerType(raw: string): bool;
export fn isValidResultOwnership(raw: string): bool;
export fn isValidCreateType(raw: string): bool;
export fn isValidCacheBehavior(raw: string): bool;
export fn isValidForcedColorsTheme(raw: string): bool;
export fn isValidSameSite(raw: string): bool;
export fn buildCdpKeyEventParams(alloc: std.mem.Allocator, eventType: string, key: string, code: string, text: string, keyCode: u32, modifiers: u8, location: u8): ![]u8;
export fn buildCdpMouseEventParams(alloc: std.mem.Allocator, eventType: string, x: f64, y: f64, buttonIdx: u8, clickCount: u32, modifiers: u8, deltaX: f64, deltaY: f64): ![]u8;
export fn buildCdpTouchEventParams(alloc: std.mem.Allocator, eventType: string, x: f64, y: f64, radiusX: f64, radiusY: f64, force: f64, touchId: u32): ![]u8;
export fn buildCdpInsertTextParams(alloc: std.mem.Allocator, text: string): ![]u8;
export fn isEventSubscribedInTree(subs: SubscriptionManager, contexts: BrowsingContextStorage, eventName: string, contextId: string): bool;
export fn collectMatchingSubscriptionIds(alloc: std.mem.Allocator, subs: SubscriptionManager, contexts: BrowsingContextStorage, eventName: string, contextId: string): !std.ArrayListUnmanaged(string);
export struct BidiBytesValue {
    kind: BytesValueType,
    value: string,
    fn toRawBytes(alloc: std.mem.Allocator): ![]u8;
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
}

export fn encodeRawBytesToBidiJson(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn unescapeJsonString(alloc: std.mem.Allocator, raw: string): ![]u8;
export fn cdpSecondsToBidiTimestampMs(sec: f64): u64;
export struct WorkerRecord {
    targetId: string,
    sessionId: string,
    realmId: string,
    url: string,
    origin: string,
    workerType: RealmType,
    ownerRealmIds: std.ArrayListUnmanaged(string),
    terminated: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addOwner(_: auto, alloc: std.mem.Allocator, ownerRealmId: string): !void;
}

export struct WorkerRealmManager {
    workers: std.ArrayListUnmanaged(WorkerRecord),
    fn init(): WorkerRealmManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerWorker(_: auto, alloc: std.mem.Allocator, targetId: string, sessionId: string, realmId: string, url: string, origin: string, wType: RealmType, ownerRealmId: string): !void;
    fn terminateByTarget(_: auto, targetId: string): bool;
    fn terminateByOwnerRealm(_: auto, ownerRealmId: string): usize;
    fn activeWorkerCount(): usize;
    fn countByType(wType: RealmType): usize;
}

export fn parseAuthenticateHeader(header: string, isProxy: bool, origin: string): AuthChallengeInfo?;
export struct AuthAttemptRecord {
    requestId: string,
    attempts: u32,
    lastScheme: string,
}

export struct AuthAttemptTracker {
    records: std.ArrayListUnmanaged(AuthAttemptRecord),
    maxAttemptsPerRequest: u32,
    fn init(maxAttempts: u32): AuthAttemptTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordAttempt(_: auto, alloc: std.mem.Allocator, requestId: string, scheme: string): !bool;
    fn attemptsFor(requestId: string): u32;
}

export fn orientationDefaultAngle(t: ScreenOrientationType): u16;
export fn orientationToCdpType(t: ScreenOrientationType): string;
export struct PixelRect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    fn centerX(): f64;
    fn centerY(): f64;
    fn containsPoint(px: f64, py: f64): bool;
    fn scaleByDpr(dpr: f64): PixelRect;
    fn area(): f64;
}

export fn computeElementClickPoint(elemRect: PixelRect, viewportW: f64, viewportH: f64, offsetX: f64, offsetY: f64): PixelRect?;
export fn formatCdpScreenOrientationJson(alloc: std.mem.Allocator, t: ScreenOrientationType, angle: u16): ![]u8;
export enum ScheduledCmdState {
    Queued = 0,
    Running = 1,
    Completed = 2,
    Failed = 3
}

export struct ScheduledBidiCommand {
    commandId: u64,
    contextKey: string,
    method: string,
    state: ScheduledCmdState,
    enqueuedAtMs: u64,
    finishedAtMs: u64,
}

export struct ContextCommandScheduler {
    items: std.ArrayListUnmanaged(ScheduledBidiCommand),
    totalCompleted: u64,
    fn init(): ContextCommandScheduler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn enqueue(_: auto, alloc: std.mem.Allocator, cmdId: u64, contextKey: string, method: string, nowMs: u64): !void;
    fn isContextBusy(contextKey: string): bool;
    fn claimNextRunnable(_: auto): ScheduledBidiCommand?;
    fn finishCommand(_: auto, cmdId: u64, succeeded: bool, nowMs: u64): bool;
    fn pendingCount(): usize;
}

export struct ParsedOrigin {
    isOpaque: bool,
    scheme: string,
    host: string,
    port: string,
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn parseUrlOrigin(url: string): ParsedOrigin;
export fn isSameOriginUrl(urlA: string, urlB: string): bool;
export fn isPotentiallyTrustworthyUrl(url: string): bool;
export fn registrableSiteHost(host: string): string;
export fn isSchemefulSameSite(urlA: string, urlB: string): bool;
export fn formatCdpProxyServer(alloc: std.mem.Allocator, cfg: ProxyConfig): ![]u8;
export fn formatCdpProxyBypassList(alloc: std.mem.Allocator, noProxyCsv: string): ![]u8;
export fn shouldBypassProxyHost(host: string, bypassList: string): bool;
export fn isValidProxyHostPort(raw: string): bool;
export fn isDirectProxy(cfg: ProxyConfig): bool;
export struct DialogEntry {
    id: u64,
    contextId: string,
    promptType: UserPromptType,
    message: string,
    defaultValue: string,
    handled: bool,
    accepted: bool,
    userText: string,
    openedAtMs: u64,
    closedAtMs: u64,
}

export struct DialogQueueManager {
    dialogs: std.ArrayListUnmanaged(DialogEntry),
    nextId: u64,
    fn init(): DialogQueueManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn openDialog(_: auto, alloc: std.mem.Allocator, contextId: string, pType: UserPromptType, message: string, defaultVal: string, nowMs: u64): !u64;
    fn findOpenForContext(contextId: string): usize?;
    fn handleDialog(_: auto, contextId: string, accept: bool, userText: string, nowMs: u64): BidiException?;
    fn openCount(): usize;
    fn dismissAllForContext(_: auto, contextId: string, nowMs: u64): usize;
}

export struct CdpSessionBinding {
    sessionId: string,
    targetId: string,
    contextId: string,
    userContextId: string,
    kind: CdpTargetKind,
    active: bool,
    commandsSent: u64,
    eventsReceived: u64,
}

export struct CdpSessionPool {
    bindings: std.ArrayListUnmanaged(CdpSessionBinding),
    fn init(): CdpSessionPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attach(_: auto, alloc: std.mem.Allocator, b: CdpSessionBinding): !void;
    fn detach(_: auto, sessionId: string): bool;
    fn findBySession(sessionId: string): CdpSessionBinding?;
    fn findByContext(contextId: string): CdpSessionBinding?;
    fn recordCommand(_: auto, sessionId: string);
    fn recordEvent(_: auto, sessionId: string);
    fn activeCount(): usize;
    fn detachAllForUserContext(_: auto, ucId: string): usize;
}

export enum CdpLogSource {
    Xml = 0,
    Javascript = 1,
    Network = 2,
    Storage = 3,
    Appcache = 4,
    Rendering = 5,
    Security = 6,
    Deprecation = 7,
    Worker = 8,
    Violation = 9,
    Intervention = 10,
    Recommendation = 11,
    Other = 12
}

export fn cdpLogLevelToBidi(raw: string): BidiLogLevel;
export fn parseCdpLogSource(raw: string): CdpLogSource;
export struct CdpLogEntryPayload {
    source: string,
    level: string,
    text: string,
    timestampMs: u64,
    url: string,
    lineNumber: u32,
    networkRequestId: string,
}

export struct CdpLogBridge {
    totalForwarded: u64,
    errorCount: u64,
    warnCount: u64,
    fn init(): CdpLogBridge;
    fn translateCdpLogEntry(_: auto, alloc: std.mem.Allocator, cdpEntry: CdpLogEntryPayload, realmId: string, contextId: string): ![]u8;
    fn translateConsoleCall(_: auto, alloc: std.mem.Allocator, method: string, text: string, realmId: string, contextId: string, timestampMs: u64): ![]u8;
}

export fn formatCdpLogDebugLine(alloc: std.mem.Allocator, e: CdpLogEntryPayload): ![]u8;
export fn logLevelAtLeast(actual: BidiLogLevel, minLevel: BidiLogLevel): bool;
export fn filterLogEntriesByLevel(alloc: std.mem.Allocator, entries: &[]BidiLogEntry, minLevel: BidiLogLevel): !std.ArrayListUnmanaged(BidiLogEntry);
