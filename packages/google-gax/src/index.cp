// Source: npm/google-gax@6.18.0 (https://github.com/googleapis/google-cloud-node, Apache-2.0) | Upstream LOC: 12033 -> CP LOC: 9640 (80.1%)
// Unified entry point for pure-CP google-gax@6.18.0

const std = @import("std");

pub const VERSION: string = "6.18.0";

export {
    Status,
    statusName,
    parseStatus,
    statusFromHttpCode,
    httpCodeFromStatus,
    isDefaultRetryable,
    ErrorInfoDetail,
    RetryInfoDetail,
    FieldViolation,
    QuotaViolation,
    HelpLink,
    ResourceInfoDetail,
    GoogleError,
    WarningRegistry,
} from "./status.cp";

export {
    BackoffSettings,
    createDefaultBackoffSettings,
    RetryOptions,
    BundleOptions,
    CallSettings,
    RetryDecision,
    RetryExecutor,
    OngoingCallState,
    OngoingCall,
    MethodConfigEntry,
    ClientSettingsMap,
} from "./gax_settings.cp";

export {
    SegmentKind,
    TemplateSegment,
    PathBinding,
    PathTemplate,
    lookupBinding,
    extractPathVariable,
} from "./path_template.cp";

export {
    KeyValueParam,
    percentEncode,
    percentEncodePath,
    percentDecode,
    buildRoutingHeader,
    parseRoutingHeader,
    HttpMethod,
    httpMethodStr,
    HttpRule,
    TranscodedRequest,
    transcodeRequest,
} from "./routing_header.cp";

export {
    PageDescriptor,
    PageResponse,
    PageRequestState,
    ResourceCollector,
    PagedApiCaller,
} from "./pagination.cp";

export {
    BundleDescriptor,
    computeBundleId,
    BundledItem,
    BundleTask,
    ScheduleOutcome,
    BundleExecutor,
} from "./bundling.cp";

export {
    LongRunningOperation,
    LongRunningDescriptor,
    OperationPoller,
    OperationsClient,
} from "./longrunning.cp";

export {
    StreamType,
    StreamDescriptor,
    StreamState,
    StreamProxy,
    StreamArrayParser,
} from "./streaming.cp";

export {
    DEFAULT_UNIVERSE_DOMAIN,
    TransportMode,
    GrpcClientOptions,
    resolveApiEndpoint,
    buildApiClientHeader,
    buildRpcHeaders,
    buildGrpcMethodPath,
    buildFallbackRpcUrl,
    ProtoWireType,
    encodeVarint,
    VarintResult,
    decodeVarint,
    zigzagEncode64,
    zigzagDecode64,
    encodeProtoTag,
    writeProtoBytesField,
    writeProtoVarintField,
    encodeProtoAny,
    ProtoAny,
    decodeProtoAny,
    ServiceMethodStub,
    GrpcClient,
} from "./grpc_fallback.cp";

export {
    MIN_CHUNK_SIZE,
    DEFAULT_CHUNK_SIZE,
    UploadState,
    ResumableUploadConfig,
    alignChunkSize,
    formatContentRange,
    formatStatusQueryRange,
    parseResumeRangeHeader,
    buildUploadInitUrl,
    crc32c,
    ChunkPlan,
    ResumableUploadSession,
} from "./resumable_upload.cp";

export {
    ObsSeverity,
    obsSeverityName,
    TraceContext,
    parseTraceparent,
    SpanAttr,
    SpanRecord,
    TracerHelper,
    ObsLogRecord,
    GaxLogger,
    isSensitiveHeader,
    redactHeaderValue,
    otelErrorType,
} from "./observability.cp";

export {
    CelExpr,
    IamBinding,
    IamPolicy,
    CloudLocation,
    LocationsClient,
    RuntimeCapabilities,
    detectCapabilities,
    camelToSnakeCase,
    snakeToCamelCase,
    normalizeHeaderKey,
} from "./services_iam_loc.cp";

export {
    TYPE_URL_ERROR_INFO,
    TYPE_URL_RETRY_INFO,
    TYPE_URL_DEBUG_INFO,
    TYPE_URL_QUOTA_FAILURE,
    TYPE_URL_PRECONDITION_FAILURE,
    TYPE_URL_BAD_REQUEST,
    TYPE_URL_REQUEST_INFO,
    TYPE_URL_RESOURCE_INFO,
    TYPE_URL_HELP,
    TYPE_URL_LOCALIZED_MESSAGE,
    DebugInfoDetail,
    PreconditionViolation,
    RequestInfoDetail,
    LocalizedMessageDetail,
    RpcStatusMessage,
    decodeRpcStatusProtobuf,
    decodeStatusDetailsBin,
    ErrorCategory,
    classifyGrpcError,
    RestErrorEnvelope,
    parseRestErrorJson,
    formatRestErrorJson,
} from "./error_details.cp";

export {
    MetadataEntry,
    MetadataMap,
    OAuth2Token,
    CredentialKind,
    CredentialsProvider,
    MtlsEndpointMode,
    parseMtlsMode,
    shouldUseMtlsEndpoint,
    GrpcChannelOptions,
    parseGrpcDurationMs,
    ServiceConfigRetryPolicy,
    buildRetryPolicyFromNames,
} from "./auth_credentials.cp";

export {
    ProtoFieldKind,
    ProtoField,
    ProtoMessage,
    ProtoDuration,
    ProtoFieldMask,
    ProtoTimestamp,
} from "./proto_codec.cp";

export {
    HttpRuleMatcher,
    FallbackHttpRequest,
    buildFallbackRestRequest,
    parseRetryAfterMs,
    encodeFieldsAsJsonObject,
    FallbackHttpResponse,
    interpretFallbackResponse,
    appendQueryParam,
} from "./http_transcoder_ext.cp";

export {
    HDR_UPLOAD_PROTOCOL,
    HDR_UPLOAD_COMMAND,
    HDR_UPLOAD_OFFSET,
    HDR_UPLOAD_STATUS,
    HDR_UPLOAD_URL,
    HDR_UPLOAD_CHUNK_GRANULARITY,
    HDR_UPLOAD_CONTENT_TYPE,
    HDR_UPLOAD_CONTENT_LENGTH,
    HDR_GOOG_HASH,
    GoogUploadStatus,
    parseGoogUploadStatus,
    encodeCrc32cBase64,
    decodeCrc32cBase64,
    GoogHashHeader,
    parseGoogHashHeader,
    formatGoogHashHeader,
    verifyPayloadCrc32c,
    UploadCheckpoint,
    ResumableByteSource,
    buildStartSessionHeaders,
    buildMultipartRelatedBody,
    ResumableUploadDriver,
} from "./resumable_engine.cp";

export {
    GRPC_FRAME_HEADER_LEN,
    GRPC_FLAG_UNCOMPRESSED,
    GRPC_FLAG_COMPRESSED,
    GRPC_WEB_FLAG_TRAILER,
    GrpcFrame,
    encodeGrpcFrame,
    encodeGrpcWebTrailerFrame,
    readGrpcFrame,
    GrpcFrameStreamDecoder,
    GrpcTrailers,
    parseGrpcWebTrailers,
    formatGrpcTimeout,
    parseGrpcTimeoutMs,
    encodeGrpcMessage,
} from "./grpc_framing.cp";

export {
    TraceStateEntry,
    TraceState,
    CloudTraceContext,
    parseCloudTraceContext,
    formatCloudLogJson,
    LATENCY_BUCKET_BOUNDS,
    RpcLatencyHistogram,
    TraceSampler,
} from "./observability_ext.cp";

export {
    OperationScope,
    ParsedOperationPath,
    parseOperationName,
    matchesOperationFilter,
    OperationProgress,
    estimateOperationProgress,
    BatchOperationTracker,
} from "./lro_ext.cp";

export {
    RetryCodeGroup,
    RetryParamPreset,
    MethodPolicySpec,
    InterfaceConfig,
    createStandardInterfaceConfig,
    ApiClientToken,
    ApiClientHeaderBuilder,
    validateBackoffSettings,
    validateBundleOptions,
    computeCallDeadlineMs,
    normalizeRpcMethodName,
} from "./client_config.cp";

export {
    AuditLogType,
    AuditLogConfig,
    RolePermissionDef,
    SetPolicyOutcome,
    ResourcePolicyRecord,
    IamPolicyManager,
    PolicyDiffSummary,
    diffIamPolicies,
} from "./iam_manager.cp";

export {
    LocationTier,
    classifyLocationTier,
    zoneToRegion,
    LocationLabel,
    EnrichedLocation,
    ListLocationsPage,
    LocationsManager,
    formatLocationName,
} from "./locations_manager.cp";

export {
    ServerStreamSession,
    ClientStreamSession,
    BidiStreamSession,
    RestChunkedArrayStream,
} from "./stream_engine.cp";

export {
    FallbackContentType,
    contentTypeHeaderValue,
    parseContentType,
    FallbackMethodDef,
    FallbackStubRegistry,
    CircuitState,
    EndpointHealthTracker,
} from "./fallback_stub_engine.cp";

export {
    Proto3JsonOptions,
    P3Kind,
    P3Field,
    Proto3JsonObject,
    parseProto3Int64,
    parseProto3UInt64,
    parseProto3Bytes,
    parseProto3Float64,
    jsonNameToProtoName,
} from "./proto3_json.cp";

export {
    ApiCallKind,
    ApiCallRequest,
    AttemptResult,
    ApiCallOutcome,
    ApiCallPipeline,
} from "./api_caller_pipeline.cp";

export {
    isValidProjectId,
    isValidGcsBucketName,
    GcsUri,
    parseGcsUri,
    BigQueryTableRef,
    parseBigQueryTableRef,
    NamedResourcePattern,
    PatternMatchResult,
    MultiPatternResourceMatcher,
    formatPubSubTopic,
    formatKmsCryptoKey,
    formatSpannerDatabase,
} from "./resource_patterns.cp";

export {
    RoutingParameterRule,
    RoutingExtractionResult,
    matchRoutingTemplate,
    DynamicRoutingExtractor,
    parseQueryString,
    encodeQueryString,
} from "./routing_extractor.cp";

export {
    PageCursorToken,
    encodePageCursor,
    decodePageCursor,
    DeduplicatingPageMerger,
    PagePrefetchBuffer,
    PaginationMetrics,
} from "./pagination_ext.cp";

export {
    LimitExceededBehavior,
    FlowController,
    estimateVarintSize,
    estimateBytesFieldSize,
    SubresponseOutcome,
    SubresponseRouter,
} from "./bundling_ext.cp";

export {
    FieldCardinality,
    ProtoType,
    ProtoFieldDesc,
    ProtoMessageDesc,
    ProtoMethodDesc,
    ProtoServiceDesc,
    ProtoDescriptorPool,
} from "./service_descriptors.cp";

export {
    SubchannelState,
    LoadBalancePolicy,
    Subchannel,
    GrpcChannelPool,
    GrpcHttp2RequestHeaders,
    buildGrpcHttp2Headers,
} from "./http2_transport.cp";

export {
    METADATA_SERVER_HOST,
    METADATA_FLAVOR_HEADER,
    METADATA_FLAVOR_VALUE,
    AdcSourceKind,
    base64UrlEncode,
    base64UrlDecode,
    ServiceAccountInfo,
    SelfSignedJwtClaims,
    buildJwtSigningInput,
    resolveAdcSource,
    buildMetadataTokenUrl,
    buildMetadataProjectIdUrl,
    buildImpersonationTokenUrl,
} from "./auth_jwt.cp";

export {
    ClientLifecycleState,
    RequestIdGenerator,
    GapicClientBase,
} from "./client_lifecycle.cp";

export {
    ComputeOpStatus,
    parseComputeOpStatus,
    computeOpStatusStr,
    ComputeOpScope,
    ComputeOperation,
    ComputeOperationsClient,
} from "./compute_lro.cp";

export {
    GrpcCompression,
    compressionName,
    parseCompression,
    negotiateCompression,
    CompressionPolicy,
    CompressionStats,
} from "./compression_codec.cp";

export {
    RetryThrottleBucket,
    DeadlineBudget,
} from "./deadline_budget.cp";

export {
    MethodMetrics,
    ClientMetricsRegistry,
} from "./client_metrics.cp";

export {
    ServiceMethodRule,
    ServiceConfigResolver,
} from "./service_config_parser.cp";

export {
    InterceptorPhase,
    InterceptorAction,
    InterceptorKind,
    InterceptorRule,
    InterceptedCallContext,
    InterceptorChain,
} from "./call_interceptors.cp";

export {
    LibraryTelemetryInfo,
    QuotaWindow,
    ApiQuotaTracker,
} from "./region_tag_telemetry.cp";

export {
    EmulatorKind,
    emulatorEnvVarName,
    ResolvedTarget,
    parseEndpointHostPort,
    resolveEmulatorOrProd,
} from "./emulator_routing.cp";

export {
    etagsMatch,
    normalizeEtagToken,
    CachedEtagEntry,
    EtagResponseCache,
} from "./etag_cache.cp";

export {
    EndpointProbeResult,
    ClientDiagnosticSnapshot,
    selectFastestEndpoint,
    countProbesByStatus,
    formatProbeLine,
} from "./client_diagnostics.cp";

export {
    isValidUniverseDomain,
    UniverseConfig,
    isPrivateServiceConnectHost,
    isRegionalRepHost,
    buildRegionalEndpoint,
    extractUniverseFromHost,
    universeDomainsEqual,
    buildUniverseTokenUri,
    buildUniverseStsUri,
    buildUniverseIamCredsHost,
    isVpcScRestrictedHost,
    isDefaultPublicUniverse,
} from "./client_universe.cp";
