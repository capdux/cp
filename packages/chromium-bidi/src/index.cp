// Source: npm/chromium-bidi@161.0.8208-0 (https://github.com/GoogleChromeLabs/chromium-bidi, Apache-2.0) | Upstream LOC: 17416 -> CP LOC: 13952 (80.1%)
// Unified entry point for pure-CP chromium-bidi@161.0.8208-0

const std = @import("std");

pub const VERSION: string = "161.0.8208-0";

export {
    ErrorCode,
    errorCodeStr,
    parseErrorCode,
    BidiException,
    BidiMessageType,
    BidiCommand,
    BidiOutgoingMessage,
    extractBidiDomain,
    extractBidiAction,
} from "./protocol_errors.cp";

export {
    CDP_ERR_INVALID_PARAMS,
    CDP_ERR_INTERNAL,
    CDP_ERR_METHOD_NOT_FOUND,
    CDP_ERR_SESSION_CLOSED,
    BoundedStringBuffer,
    DeferredState,
    DeferredString,
    IdWrapper,
    CooperativeMutex,
    ProcessingQueue,
    CM_TO_INCHES,
    cmToInches,
    inchesToCm,
    pxToInches,
    countUtf8Codepoints,
    UuidGenerator,
    ParsedBidiUrl,
    parseBidiUrl,
    defaultPortForProtocol,
    EmitterListener,
    BidiEventEmitter,
} from "./utils_core.cp";

export {
    CdpTargetKind,
    parseCdpTargetKind,
    CdpCommandMessage,
    CdpIncomingMessage,
    CdpTarget,
    PendingCdpRequest,
    CdpConnection,
    CdpTargetManager,
} from "./cdp_connection.cp";

export {
    BidiSubscription,
    SubscriptionManager,
    matchesEventName,
    BufferedBidiEvent,
    EventManager,
    SessionStatusResult,
    SessionProcessor,
} from "./session_manager.cp";

export {
    DEFAULT_USER_CONTEXT_ID,
    ClientWindowState,
    clientWindowStateStr,
    parseClientWindowState,
    ClientWindowInfo,
    DownloadBehaviorKind,
    DownloadBehavior,
    UserContextInfo,
    UserContextStorage,
    ContextConfig,
    ContextConfigStorage,
} from "./browser_context.cp";

export {
    ReadinessState,
    parseReadinessState,
    CreateContextType,
    UserPromptType,
    BidiViewport,
    PrintOptions,
    ScreenshotClip,
    ActiveUserPrompt,
    BrowsingContextNode,
    BrowsingContextStorage,
} from "./browsing_context.cp";

export {
    NavigationPhase,
    NavigationEvent,
    NavigationRecord,
    NavigationTracker,
} from "./navigation_tracker.cp";

export {
    RealmType,
    realmTypeStr,
    RealmInfo,
    RealmStorage,
    PreloadScriptEntry,
    PreloadScriptStorage,
    SharedId,
    parseSharedId,
    JsStackFrame,
    JsExceptionDetails,
} from "./script_realm.cp";

export {
    InterceptPhase,
    interceptPhaseStr,
    BidiUrlPattern,
    NetworkIntercept,
    NetworkHeader,
    NetworkRequestRecord,
    CacheBehavior,
    DataCollectorEntry,
    NetworkStorage,
} from "./network_core.cp";

export {
    CookieSameSite,
    sameSiteStr,
    BidiCookie,
    CookieFilter,
    domainMatches,
    CookieStorage,
} from "./storage_cookies.cp";

export {
    KeyDefinition,
    MOD_ALT,
    MOD_CTRL,
    MOD_META,
    MOD_SHIFT,
    lookupUsKey,
    normalizeWebDriverPuaKey,
    modifierBitForKey,
} from "./keyboard_us_layout.cp";

export {
    InputSourceKind,
    PointerSubType,
    ActionOriginKind,
    ActionStepKind,
    InputActionStep,
    InputSourceState,
    DispatchedInputEvent,
    InputActionDispatcher,
} from "./input_actions.cp";

export {
    BidiLogLevel,
    bidiLogLevelStr,
    consoleMethodToLogLevel,
    BidiLogEntry,
    LogManager,
    GeolocationOverride,
    ScreenOrientationType,
    ScreenOrientationOverride,
    ForcedColorsTheme,
    EmulationState,
    EmulationProcessor,
} from "./log_emulation.cp";

export {
    PermissionState,
    PermissionGrant,
    PermissionsProcessor,
    BluetoothAdapterState,
    SimulatedBluetoothPeripheral,
    BluetoothProcessor,
    ExtensionInstallKind,
    InstalledExtension,
    WebExtensionProcessor,
    AutofillAddress,
    PrefetchStatusEvent,
} from "./extensions_domains.cp";

export {
    AclEffect,
    AclRule,
    AclAuditEntry,
    AclManager,
    aclPatternMatches,
} from "./acl_security.cp";

export {
    BidiServer,
} from "./command_processor.cp";

export {
    KNOWN_BIDI_METHODS,
    KNOWN_BIDI_EVENTS,
    isKnownBidiMethod,
    isKnownBidiEvent,
    listMethodsForDomain,
    listEventsForDomain,
} from "./protocol_schema.cp";

export {
    ResultOwnership,
    ShadowTreeMode,
    SerializationOptions,
    BidiValueType,
    bidiValueTypeStr,
    RemoteValue,
    PinnedHandle,
    RemoteHandleRegistry,
    ChannelBinding,
} from "./serialization_engine.cp";

export {
    LocatorKind,
    InnerTextMatchType,
    NodeLocator,
    DomNodeSnapshot,
    locateMatchingNodes,
} from "./locator_engine.cp";

export {
    cdpPageNavigateParams,
    cdpPageReloadParams,
    cdpHandleDialogParams,
    cdpSetViewportParams,
    cdpSetGeolocationParams,
    cdpSetTimezoneParams,
    cdpSetUserAgentParams,
    cdpSetCacheDisabledParams,
    cdpFetchFailRequestParams,
    cdpFetchContinueRequestParams,
    cdpRuntimeEvaluateParams,
    cdpCreateTargetParams,
    cdpCloseTargetParams,
    cdpCaptureScreenshotParams,
} from "./cdp_domains.cp";

export {
    InitiatorKind,
    initiatorKindStr,
    parseCdpInitiatorType,
    RequestInitiator,
    FetchTimingInfo,
    AuthChallengeInfo,
    HeaderBag,
    parseCookieRequestHeader,
    RequestFsmPhase,
    NetworkRequestFsm,
    defaultHttpStatusText,
} from "./network_request_fsm.cp";

export {
    DownloadStatus,
    DownloadRecord,
    DownloadTracker,
    SessionHistoryItem,
    SessionHistoryStack,
    serializeBrowsingContextTree,
    countDescendants,
} from "./browsing_context_tree.cp";

export {
    PointerWaypoint,
    interpolatePointerMove,
    validateViewportTarget,
    TouchContact,
    MultiTouchTracker,
    TickSlice,
    SourceActionSequence,
    buildSynchronizedTicks,
    requiresShiftOnUsLayout,
    unshiftedBaseKey,
} from "./action_timeline.cp";

export {
    CdpFetchPattern,
    bidiPatternToCdpFetchPattern,
    TargetPreloadHandle,
    PreloadTargetRegistry,
    bootstrapTargetSession,
} from "./cdp_target_bridge.cp";

export {
    ProxyType,
    parseProxyType,
    ProxyConfig,
    PromptHandlerAction,
    parsePromptHandlerAction,
    UserPromptHandlerConfig,
    SessionNewParams,
    SessionSubscribeParams,
    SessionUnsubscribeParams,
    CreateUserContextParams,
    RemoveUserContextParams,
    SetClientWindowStateParams,
    SetDownloadBehaviorParams,
} from "./parser_session_browser.cp";

export {
    ScreenshotFormat,
    parseScreenshotFormat,
    screenshotFormatMime,
    ScreenshotOrigin,
    ActivateParams,
    CaptureScreenshotParams,
    CloseContextParams,
    CreateContextParams,
    GetTreeParams,
    HandleUserPromptParams,
    LocateNodesParams,
    NavigateParams,
    PrintParams,
    ReloadParams,
    SetViewportParams,
    TraverseHistoryParams,
} from "./parser_context.cp";

export {
    ScriptTarget,
    EvaluateParams,
    CallFunctionParams,
    AddPreloadScriptParams,
    RemovePreloadScriptParams,
    DisownParams,
    GetRealmsParams,
    EvaluateResultKind,
    EvaluateResultSummary,
} from "./parser_script.cp";

export {
    ContinueAuthAction,
    parseContinueAuthAction,
    AddInterceptParams,
    RemoveInterceptParams,
    ContinueRequestParams,
    ContinueResponseParams,
    ContinueWithAuthParams,
    FailRequestParams,
    ProvideResponseParams,
    AddDataCollectorParams,
    GetNetworkDataParams,
    SetCacheBehaviorParams,
    SetExtraHeadersParams,
} from "./parser_network.cp";

export {
    SetFilesParams,
    ReleaseActionsParams,
    StorageCookieQueryParams,
    StorageSetCookieParams,
    SetGeolocationParams,
    SetTouchOverrideParams,
    SetForcedColorsParams,
    SetPermissionParams,
    SimulateAdapterParams,
    InstallExtensionParams,
    UninstallExtensionParams,
} from "./parser_input_storage_emu.cp";

export {
    GattCharProperties,
    SimulatedGattDescriptor,
    SimulatedGattCharacteristic,
    SimulatedGattService,
    DeviceSelectionPrompt,
    GattResponseRecord,
    BluetoothGattSimulator,
} from "./bluetooth_gatt.cp";

export {
    NetworkBodyType,
    StoredNetworkBody,
    CollectorQuotaState,
    NetworkDataStore,
} from "./network_data_store.cp";

export {
    ScriptMessageEvent,
    ChannelProxyEntry,
    ChannelProxyManager,
    SandboxWorldRecord,
    SandboxWorldStorage,
    WorkerOwnerLink,
} from "./channel_proxy.cp";

export {
    MapperOptions,
    parseJsonRpcId,
    parseJsonRpcStringField,
    parseBidiCommandJson,
    TransportCounters,
    MemoryBidiTransport,
} from "./bidi_tab_transport.cp";

export {
    CdpEventCategory,
    classifyCdpEvent,
    mapCdpEventToBidiEvent,
    CdpEventMetrics,
} from "./cdp_event_router.cp";

export {
    US_KEYBOARD_TABLE,
    findKeyByCode,
    findKeyByChar,
    isNumpadCode,
    resolveKeyText,
} from "./keyboard_full_tables.cp";

export {
    appendJsonQuoted,
    formatContextLifecycleEventJson,
    formatNavigationInfoJson,
    formatUserPromptOpenedJson,
    formatUserPromptClosedJson,
    formatRealmCreatedJson,
    formatRealmDestroyedJson,
    formatLogEntryAddedJson,
    formatNetworkFetchErrorJson,
    formatFileDialogOpenedJson,
} from "./bidi_event_serializers.cp";

export {
    parseSetCookieHeader,
    formatSetCookieHeader,
    encodeBasicAuthHeader,
    isValidHttpHeaderName,
    isValidHttpHeaderValue,
    isTextualMimeType,
} from "./network_headers_cookies.cp";

export {
    LocalValueArg,
    CdpRemoteObject,
    cdpRemoteObjectToBidi,
    formatStackTraceJson,
} from "./script_deep_serializer.cp";

export {
    CdpTranslationResult,
    BidiCdpTranslator,
} from "./bidi_cdp_mapper.cp";

export {
    CdpFrameInfo,
    parseCdpFrameInfo,
    CdpTargetInfoDecoded,
    parseCdpTargetInfo,
    CdpExecContextInfo,
    parseCdpExecContextInfo,
    parseCdpCookieJson,
    CdpLayoutMetrics,
    mapCdpErrorToBidi,
} from "./cdp_response_decoder.cp";

export {
    ScopedExtraHeaders,
    ExtraHeadersRegistry,
    RedirectHop,
    RedirectChainTracker,
    buildCdpContinueWithAuthParams,
} from "./network_interceptor_engine.cp";

export {
    DOM_ELEMENT_NODE,
    DOM_ATTRIBUTE_NODE,
    DOM_TEXT_NODE,
    DOM_CDATA_NODE,
    DOM_COMMENT_NODE,
    DOM_DOCUMENT_NODE,
    DOM_DOCUMENT_TYPE_NODE,
    DOM_DOCUMENT_FRAGMENT_NODE,
    DomAttribute,
    DomNodeProperties,
    AxTreeNode,
    queryAccessibilityTree,
} from "./dom_accessibility_tree.cp";

export {
    BrandVersion,
    ClientHintsMetadata,
    NetworkConditionsProfile,
    ScreenAreaOverride,
} from "./emulation_cdp_bridge.cp";

export {
    CddlFieldType,
    CddlFieldRule,
    CddlValidationOutcome,
    CddlCommandSchema,
    jsonHasKey,
    CddlSchemaRegistry,
} from "./cddl_validator.cp";

export {
    PreloadingStatus,
    preloadingStatusStr,
    PrefetchRecord,
    SpeculationProcessor,
    DigitalCredentialRecord,
    DigitalCredentialsProcessor,
    AutofillCreditCard,
    AutofillProcessor,
} from "./speculation_digital_creds.cp";

export {
    PaperSizeCm,
    PAPER_LETTER,
    PAPER_A4,
    PAPER_LEGAL,
    PAPER_TABLOID,
    PageRangeSpan,
    parsePageRanges,
    intersectClipWithBounds,
    bidiQualityToCdpQuality,
} from "./screenshot_print_codec.cp";

export {
    remoteValueToConsoleText,
    formatConsoleArgs,
    ConsoleCounter,
    ConsoleTimer,
    ConsoleStateTracker,
} from "./console_log_formatter.cp";

export {
    CapabilityRequest,
    HostBrowserCapabilities,
    NegotiatedCapabilities,
    matchesCapabilityRequest,
    negotiateSessionCapabilities,
} from "./session_capabilities.cp";

export {
    CdpTargetAttachedEvent,
    CdpTargetDetachedEvent,
    CdpFrameAttachedEvent,
    CdpFrameDetachedEvent,
    CdpFrameNavigatedEvent,
    CdpLifecycleEvent,
    CdpDialogOpeningEvent,
    CdpDialogClosedEvent,
    CdpDownloadWillBeginEvent,
    CdpDownloadProgressEvent,
    CdpExecContextCreatedEvent,
    CdpExecContextDestroyedEvent,
    CdpConsoleApiCalledEvent,
    CdpExceptionThrownEvent,
    CdpRequestWillBeSentEvent,
    CdpResponseReceivedEvent,
    CdpLoadingFinishedEvent,
    CdpLoadingFailedEvent,
    CdpFetchRequestPausedEvent,
    CdpFetchAuthRequiredEvent,
    formatCdpRequestSummaryJson,
    formatCdpTargetAttachedJson,
} from "./cdp_protocol_types.cp";

export {
    buildSessionStatusResult,
    buildSessionNewResult,
    buildSubscribeResult,
    buildCreateContextResult,
    buildNavigateResult,
    buildBase64DataResult,
    buildGetUserContextsResult,
    buildGetClientWindowsResult,
    buildGetRealmsResult,
    buildAddPreloadScriptResult,
    buildAddInterceptResult,
    buildAddDataCollectorResult,
    buildGetCookiesResult,
    buildInstallExtensionResult,
} from "./bidi_result_builders.cp";

export {
    wildcardMatch,
    escapeUrlPatternChars,
    unescapeUrlPatternChars,
    CompiledUrlPattern,
    UrlPatternMatcherSet,
} from "./url_pattern_engine.cp";

export {
    DocumentPhase,
    phaseSatisfiesReadiness,
    FrameLifecycleState,
    FrameLifecycleRegistry,
} from "./frame_lifecycle_fsm.cp";

export {
    pointerButtonToCdpName,
    pointerButtonToCdpMask,
    ClickStreakTracker,
    FileInputTarget,
    validateSetFiles,
    FileDialogRecord,
    FileDialogTracker,
} from "./input_file_drag.cp";

export {
    StoragePartitionKey,
    extractOriginFromUrl,
    resolveStoragePartition,
    formatCdpStorageGetCookies,
    formatCdpStorageClearCookies,
    formatCdpDeleteCookieParams,
    isCookieExpired,
    cookiePathMatches,
} from "./cdp_storage_domain.cp";

export {
    wrapPreloadScriptSource,
    buildCdpAddPreloadParams,
    buildCdpRemovePreloadParams,
    buildCdpCreateIsolatedWorldParams,
    looksLikeFunctionDeclaration,
} from "./script_preload_injector.cp";

export {
    NetworkTrafficMetrics,
} from "./network_timing_har.cp";

export {
    ClientWindowManager,
} from "./browser_window_manager.cp";

export {
    TranscriptDirection,
    directionStr,
    TranscriptRecord,
    SessionTranscriptRecorder,
} from "./bidi_session_recorder.cp";

export {
    NetErrorCategory,
    NetErrorInfo,
    classifyChromiumNetError,
    defaultFailRequestCdpReason,
} from "./cdp_error_catalog.cp";

export {
    CdpSendCommandParams,
    CdpGetSessionParams,
    CdpResolveRealmParams,
    CdpExtensionProcessor,
} from "./bidi_goog_ext.cp";

export {
    SecurityState,
    CertificateErrorEvent,
    SecurityPolicyManager,
} from "./cdp_security_domain.cp";

export {
    FetchEnablePlan,
    synthesizeFetchEnablePlan,
} from "./cdp_fetch_router.cp";

export {
    resolvePromptHandler,
    promptHandlerStr,
    userPromptTypeStr,
    AutoPromptDecision,
    decideAutoPromptHandling,
} from "./browsing_context_events.cp";

export {
    buildCallFunctionScript,
    buildCdpCallFunctionOnParams,
} from "./script_call_builder.cp";

export {
    CookieSyncStats,
    syncResponseSetCookies,
    buildRequestCookieHeader,
} from "./network_cookie_jar_sync.cp";

export {
    BidiMapper,
} from "./bidi_mapper_facade.cp";

export {
    BidiParserMode,
    ParsedCommandCheck,
    BidiProtocolParser,
} from "./protocol_parser_full.cp";

export {
    MockBrowserTab,
    MockCdpBrowser,
} from "./cdp_mock_browser.cp";

export {
    BidiWsRoute,
    parseBidiWsPath,
    formatBidiWebSocketUrl,
    BidiWsClient,
    BidiWsClientHub,
} from "./websocket_bidi_framing.cp";

export {
    BidiMapperSnapshot,
    captureMapperSnapshot,
} from "./bidi_diagnostics.cp";

export {
    BytesValueType,
    bytesValueTypeStr,
    parseBytesValueType,
    parseUserPromptTypeStr,
    OrientationNatural,
    orientationNaturalStr,
    CollectorType,
    STANDARD_PERMISSION_NAMES,
    isStandardPermissionName,
    GattCharEventType,
    gattCharEventTypeStr,
    GattDescEventType,
    gattDescEventTypeStr,
    isValidPointerType,
    isValidResultOwnership,
    isValidCreateType,
    isValidCacheBehavior,
    isValidForcedColorsTheme,
    isValidSameSite,
} from "./bidi_protocol_enums.cp";

export {
    buildCdpKeyEventParams,
    buildCdpMouseEventParams,
    buildCdpTouchEventParams,
    buildCdpInsertTextParams,
} from "./cdp_input_encoder.cp";

export {
    isEventSubscribedInTree,
    collectMatchingSubscriptionIds,
} from "./bidi_event_filter.cp";

export {
    BidiBytesValue,
    encodeRawBytesToBidiJson,
    unescapeJsonString,
    cdpSecondsToBidiTimestampMs,
} from "./bidi_codec_utils.cp";

export {
    WorkerRecord,
    WorkerRealmManager,
} from "./bidi_worker_manager.cp";

export {
    parseAuthenticateHeader,
    AuthAttemptRecord,
    AuthAttemptTracker,
} from "./bidi_network_auth.cp";

export {
    orientationDefaultAngle,
    orientationToCdpType,
    PixelRect,
    computeElementClickPoint,
    formatCdpScreenOrientationJson,
} from "./bidi_screen_metrics.cp";

export {
    ScheduledCmdState,
    ScheduledBidiCommand,
    ContextCommandScheduler,
} from "./bidi_command_queue.cp";

export {
    ParsedOrigin,
    parseUrlOrigin,
    isSameOriginUrl,
    isPotentiallyTrustworthyUrl,
    registrableSiteHost,
    isSchemefulSameSite,
} from "./bidi_origin_utils.cp";

export {
    formatCdpProxyServer,
    formatCdpProxyBypassList,
    shouldBypassProxyHost,
    isValidProxyHostPort,
    isDirectProxy,
} from "./bidi_proxy_pac.cp";

export {
    DialogEntry,
    DialogQueueManager,
} from "./bidi_dialog_queue.cp";

export {
    CdpSessionBinding,
    CdpSessionPool,
} from "./bidi_cdp_session_pool.cp";

export {
    CdpLogSource,
    cdpLogLevelToBidi,
    parseCdpLogSource,
    CdpLogEntryPayload,
    CdpLogBridge,
    formatCdpLogDebugLine,
    logLevelAtLeast,
    filterLogEntriesByLevel,
} from "./bidi_cdp_log_bridge.cp";
