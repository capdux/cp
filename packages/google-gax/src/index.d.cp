// Type definitions for CP

export enum Status {
    OK = 0,
    CANCELLED = 1,
    UNKNOWN = 2,
    INVALID_ARGUMENT = 3,
    DEADLINE_EXCEEDED = 4,
    NOT_FOUND = 5,
    ALREADY_EXISTS = 6,
    PERMISSION_DENIED = 7,
    RESOURCE_EXHAUSTED = 8,
    FAILED_PRECONDITION = 9,
    ABORTED = 10,
    OUT_OF_RANGE = 11,
    UNIMPLEMENTED = 12,
    INTERNAL = 13,
    UNAVAILABLE = 14,
    DATA_LOSS = 15,
    UNAUTHENTICATED = 16
}

export fn statusName(s: Status): string;
export fn parseStatus(name: string): Status;
export fn statusFromHttpCode(httpCode: u16): Status;
export fn httpCodeFromStatus(s: Status): u16;
export fn isDefaultRetryable(s: Status): bool;
export class ErrorInfoDetail {
    reason: string,
    domain: string,
    metadataKeys: std.ArrayListUnmanaged(string),
    metadataVals: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addMeta(_: auto, alloc: std.mem.Allocator, k: string, v: string): !void;
    fn getMeta(k: string): string?;
}

export class RetryInfoDetail {
    retryDelayMs: u64,
}

export class FieldViolation {
    field: string,
    description: string,
}

export class QuotaViolation {
    subject: string,
    description: string,
}

export class HelpLink {
    description: string,
    url: string,
}

export class ResourceInfoDetail {
    resourceType: string,
    resourceName: string,
    owner: string,
    description: string,
}

export class GoogleError {
    code: Status,
    message: string,
    note: string,
    reason: string,
    domain: string,
    retryDelayMs: u64?,
    fieldViolations: std.ArrayListUnmanaged(FieldViolation),
    quotaViolations: std.ArrayListUnmanaged(QuotaViolation),
    helpLinks: std.ArrayListUnmanaged(HelpLink),
    resourceInfo: ResourceInfoDetail?,
    fn init(code: Status, message: string): GoogleError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setErrorInfo(_: auto, reason: string, domain: string);
    fn addFieldViolation(_: auto, alloc: std.mem.Allocator, field: string, desc: string): !void;
    fn addQuotaViolation(_: auto, alloc: std.mem.Allocator, subject: string, desc: string): !void;
    fn addHelpLink(_: auto, alloc: std.mem.Allocator, desc: string, url: string): !void;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class WarningRegistry {
    emittedCodes: std.ArrayListUnmanaged(string),
    messages: std.ArrayListUnmanaged(string),
    fn init(): WarningRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn warnOnce(_: auto, alloc: std.mem.Allocator, code: string, message: string): !bool;
    fn count(): usize;
}

export class BackoffSettings {
    initialRetryDelayMillis: u64,
    retryDelayMultiplier: f64,
    maxRetryDelayMillis: u64,
    initialRpcTimeoutMillis: u64,
    rpcTimeoutMultiplier: f64,
    maxRpcTimeoutMillis: u64,
    totalTimeoutMillis: u64,
    maxRetries: u32,
}

export fn createDefaultBackoffSettings(): BackoffSettings;
export class RetryOptions {
    retryCodes: std.ArrayListUnmanaged(Status),
    backoffSettings: BackoffSettings,
    fn init(backoff: BackoffSettings): RetryOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addCode(_: auto, alloc: std.mem.Allocator, code: Status): !void;
    fn isRetryable(code: Status): bool;
    fn clone(alloc: std.mem.Allocator): !RetryOptions;
}

export class BundleOptions {
    elementCountThreshold: usize,
    elementCountLimit: usize,
    requestByteThreshold: usize,
    requestByteLimit: usize,
    delayThreshold: u64,
    isBundlingEnabled: bool,
}

export class CallSettings {
    timeoutMs: u64,
    maxRetries: u32,
    autoPaginate: bool,
    pageToken: string,
    pageSize: u32,
    maxResults: usize,
    isBundling: bool,
    longrunning: bool,
    apiName: string,
    backoff: BackoffSettings,
    retryOnUnavailable: bool,
    retryOnDeadlineExceeded: bool,
    retryOnResourceExhausted: bool,
    retryOnAborted: bool,
    retryOnInternal: bool,
    fn merge(overrideOpts: CallSettings): CallSettings;
    fn shouldRetryStatus(code: Status): bool;
}

export class RetryDecision {
    shouldRetry: bool,
    delayMs: u64,
    nextRpcTimeoutMs: u64,
    attemptNumber: u32,
    stopReason: string,
}

export class RetryExecutor {
    backoff: BackoffSettings,
    startTimeMs: u64,
    currentDelayMs: u64,
    currentRpcTimeoutMs: u64,
    attempts: u32,
    prngState: u64,
    fn init(backoff: BackoffSettings, nowMs: u64, seed: u64): RetryExecutor;
    fn nextRandomUnit(_: auto): f64;
    fn evaluateFailure(_: auto, status: Status, isRetryable: bool, nowMs: u64, serverRetryDelayMs: u64?): RetryDecision;
}

export enum OngoingCallState {
    Pending = 0,
    Running = 1,
    Completed = 2,
    Cancelled = 3,
    Failed = 4
}

export class OngoingCall {
    id: u64,
    state: OngoingCallState,
    deadlineMs: u64,
    attempts: u32,
    lastStatus: Status,
    fn init(id: u64, nowMs: u64, timeoutMs: u64): OngoingCall;
    fn start(_: auto);
    fn cancel(_: auto);
    fn complete(_: auto);
    fn fail(_: auto, status: Status);
    fn isExpired(nowMs: u64): bool;
    fn isCancelled(): bool;
}

export class MethodConfigEntry {
    methodName: string,
    retryPolicyName: string,
    timeoutMs: u64,
    isBundling: bool,
}

export class ClientSettingsMap {
    names: std.ArrayListUnmanaged(string),
    settings: std.ArrayListUnmanaged(CallSettings),
    fn init(): ClientSettingsMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, method: string, cfg: CallSettings): !void;
    fn get(method: string): CallSettings?;
}

export enum SegmentKind {
    Literal = 0,
    SingleWildcard = 1,
    PathWildcard = 2,
    NestedBinding = 3
}

export class TemplateSegment {
    kind: SegmentKind,
    literal: string,
    bindingName: string,
    pattern: string,
}

export class PathBinding {
    name: string,
    value: string,
}

export class PathTemplate {
    raw: string,
    segments: std.ArrayListUnmanaged(TemplateSegment),
    bindingCount: usize,
    fn parse(alloc: std.mem.Allocator, template: string): !PathTemplate;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn match(alloc: std.mem.Allocator, pathIn: string): !std.ArrayListUnmanaged(PathBinding)?;
    fn matchRecursive(alloc: std.mem.Allocator, parts: &[]string, segIdx: usize, partIdx: usize, bindings: &mut std.ArrayListUnmanaged(PathBinding)): !bool;
    fn render(alloc: std.mem.Allocator, bindings: &[]PathBinding): ![]u8;
    fn variableNames(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(string);
}

export fn lookupBinding(bindings: &[]PathBinding, name: string): string?;
export fn extractPathVariable(alloc: std.mem.Allocator, template: string, path: string, varName: string): !([]u8)?;
export class KeyValueParam {
    key: string,
    value: string,
}

export fn percentEncode(alloc: std.mem.Allocator, input: string): ![]u8;
export fn percentEncodePath(alloc: std.mem.Allocator, input: string, preserveSlash: bool): ![]u8;
export fn percentDecode(alloc: std.mem.Allocator, input: string): ![]u8;
export fn buildRoutingHeader(alloc: std.mem.Allocator, params: &[]KeyValueParam): ![]u8;
export fn parseRoutingHeader(alloc: std.mem.Allocator, header: string): !std.ArrayListUnmanaged(KeyValueParam);
export enum HttpMethod {
    GET = 0,
    POST = 1,
    PUT = 2,
    PATCH = 3,
    DELETE = 4
}

export fn httpMethodStr(m: HttpMethod): string;
export class HttpRule {
    method: HttpMethod,
    uriTemplate: string,
    body: string,
}

export class TranscodedRequest {
    httpMethod: HttpMethod,
    url: []u8,
    queryString: []u8,
    bodyField: string,
    matchedBindings: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn transcodeRequest(alloc: std.mem.Allocator, rule: HttpRule, fields: &[]KeyValueParam): !TranscodedRequest?;
export class PageDescriptor {
    requestPageTokenField: string,
    responsePageTokenField: string,
    resourceField: string,
    requestPageSizeField: string,
}

export class PageResponse {
    items: std.ArrayListUnmanaged(string),
    nextPageToken: string,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PageRequestState {
    pageToken: string,
    pageSize: u32,
    pageIndex: usize,
    done: bool,
}

export class ResourceCollector {
    maxResults: usize,
    resources: std.ArrayListUnmanaged(string),
    pagesCollected: usize,
    lastNextPageToken: string,
    exhausted: bool,
    fn init(maxResults: usize): ResourceCollector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushPage(_: auto, alloc: std.mem.Allocator, pageItems: &[]string, nextToken: string): !bool;
    fn remainingCapacity(): usize;
}

export class PagedApiCaller {
    descriptor: PageDescriptor,
    state: PageRequestState,
    autoPaginate: bool,
    maxResults: usize,
    totalYielded: usize,
    fn init(desc: PageDescriptor, pageSize: u32, maxResults: usize, autoPaginate: bool): PagedApiCaller;
    fn effectivePageSize(): u32;
    fn onPageReceived(_: auto, itemCount: usize, nextPageToken: string): bool;
    fn hasNextPage(): bool;
}

export class BundleDescriptor {
    bundledField: string,
    requestDiscriminatorFields: &[]string,
    subresponseField: string,
}

export fn computeBundleId(alloc: std.mem.Allocator, values: &[]string): ![]u8;
export class BundledItem {
    requestId: u64,
    elementCount: usize,
    byteSize: usize,
    payload: string,
    cancelled: bool,
}

export class BundleTask {
    bundleId: string,
    items: std.ArrayListUnmanaged(BundledItem),
    totalElements: usize,
    totalBytes: usize,
    createdAtMs: u64,
    dispatched: bool,
    fn init(bundleId: string, nowMs: u64): BundleTask;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn wouldExceedLimit(opts: BundleOptions, elemCount: usize, byteSize: usize): bool;
    fn reachedThreshold(opts: BundleOptions, nowMs: u64): bool;
    fn extend(_: auto, alloc: std.mem.Allocator, item: BundledItem): !void;
    fn cancelItem(_: auto, requestId: u64): bool;
    fn activeItemCount(): usize;
    fn splitSubresponses(alloc: std.mem.Allocator, allResponses: &[]string): !std.ArrayListUnmanaged([]const string);
}

export enum ScheduleOutcome {
    Buffered = 0,
    ReadyToFlush = 1,
    FlushedPreviousAndBuffered = 2,
    RejectedExceedsLimit = 3
}

export class BundleExecutor {
    options: BundleOptions,
    tasks: std.ArrayListUnmanaged(BundleTask),
    flushedCount: u64,
    nextReqId: u64,
    fn init(opts: BundleOptions): BundleExecutor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findTaskIndex(bundleId: string): usize?;
    fn schedule(_: auto, alloc: std.mem.Allocator, bundleId: string, elemCount: usize, byteSize: usize, payload: string, nowMs: u64): !ScheduleOutcome;
    fn flushExpired(_: auto, nowMs: u64): usize;
}

export class LongRunningOperation {
    name: string,
    metadataTypeUrl: string,
    metadataPayload: string,
    done: bool,
    hasError: bool,
    errorCode: Status,
    errorMessage: string,
    responseTypeUrl: string,
    responsePayload: string,
    fn isSucceeded(): bool;
    fn isFailed(): bool;
    fn toError(): GoogleError?;
}

export class LongRunningDescriptor {
    responseTypeName: string,
    metadataTypeName: string,
}

export class OperationPoller {
    latest: LongRunningOperation,
    backoff: BackoffSettings,
    currentPollDelayMs: u64,
    pollCount: u32,
    startedAtMs: u64,
    cancelled: bool,
    fn init(initialOp: LongRunningOperation, backoff: BackoffSettings, nowMs: u64): OperationPoller;
    fn update(_: auto, op: LongRunningOperation);
    fn nextPollDelayMs(nowMs: u64): u64?;
    fn cancel(_: auto);
}

export class OperationsClient {
    operations: std.ArrayListUnmanaged(LongRunningOperation),
    fn init(): OperationsClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn upsertOperation(_: auto, alloc: std.mem.Allocator, op: LongRunningOperation): !void;
    fn getOperation(name: string): LongRunningOperation?;
    fn cancelOperation(_: auto, name: string): bool;
    fn deleteOperation(_: auto, name: string): bool;
    fn listOperations(alloc: std.mem.Allocator, namePrefix: string): !std.ArrayListUnmanaged(LongRunningOperation);
}

export enum StreamType {
    ServerStreaming = 1,
    ClientStreaming = 2,
    BidiStreaming = 3
}

export class StreamDescriptor {
    streamType: StreamType,
    rest: bool,
}

export enum StreamState {
    Init = 0,
    Open = 1,
    HalfClosed = 2,
    Ended = 3,
    Cancelled = 4,
    Errored = 5
}

export class StreamProxy {
    streamType: StreamType,
    state: StreamState,
    corked: bool,
    outboundQueue: std.ArrayListUnmanaged(string),
    inboundQueue: std.ArrayListUnmanaged(string),
    lastStatus: Status,
    retryAttempts: u32,
    fn init(streamType: StreamType): StreamProxy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn open(_: auto);
    fn write(_: auto, alloc: std.mem.Allocator, msg: string): !bool;
    fn pushInbound(_: auto, alloc: std.mem.Allocator, msg: string): !void;
    fn readInbound(_: auto): string?;
    fn halfClose(_: auto);
    fn end(_: auto);
    fn cancel(_: auto);
    fn fail(_: auto, code: Status);
}

export class StreamArrayParser {
    buf: std.ArrayListUnmanaged(u8),
    depth: i32,
    inString: bool,
    escaped: bool,
    insideArray: bool,
    objStart: usize?,
    objectsEmitted: u64,
    fn init(): StreamArrayParser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feed(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !std.ArrayListUnmanaged([]u8);
}

export enum TransportMode {
    Grpc = 0,
    FallbackProto = 1,
    FallbackRest = 2
}

export class GrpcClientOptions {
    servicePath: string,
    port: u16,
    universeDomain: string,
    apiEndpoint: string,
    apiKey: string,
    quotaProjectId: string,
    fallback: TransportMode,
    useMtls: bool,
    clientLibName: string,
    clientLibVersion: string,
}

export fn resolveApiEndpoint(alloc: std.mem.Allocator, opts: GrpcClientOptions, defaultServiceHost: string): ![]u8;
export fn buildApiClientHeader(alloc: std.mem.Allocator, libName: string, libVer: string, transport: TransportMode): ![]u8;
export fn buildRpcHeaders(alloc: std.mem.Allocator, opts: GrpcClientOptions, bearerToken: string, routingHeader: string): !std.ArrayListUnmanaged(KeyValueParam);
export fn buildGrpcMethodPath(alloc: std.mem.Allocator, fullServiceName: string, methodName: string): ![]u8;
export fn buildFallbackRpcUrl(alloc: std.mem.Allocator, host: string, port: u16, fullServiceName: string, methodName: string): ![]u8;
export enum ProtoWireType {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5
}

export fn encodeVarint(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), valIn: u64): !void;
export class VarintResult {
    value: u64,
    bytesRead: usize,
}

export fn decodeVarint(data: &[]u8): VarintResult?;
export fn zigzagEncode64(v: i64): u64;
export fn zigzagDecode64(u: u64): i64;
export fn encodeProtoTag(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fieldNum: u32, wireType: ProtoWireType): !void;
export fn writeProtoBytesField(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fieldNum: u32, payload: &[]u8): !void;
export fn writeProtoVarintField(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), fieldNum: u32, val: u64): !void;
export fn encodeProtoAny(alloc: std.mem.Allocator, typeUrl: string, valueBytes: &[]u8): ![]u8;
export class ProtoAny {
    typeUrl: string,
    value: &[]u8,
}

export fn decodeProtoAny(data: &[]u8): ProtoAny;
export class ServiceMethodStub {
    serviceName: string,
    methodName: string,
    transport: TransportMode,
    requestCount: u64,
}

export class GrpcClient {
    options: GrpcClientOptions,
    stubs: std.ArrayListUnmanaged(ServiceMethodStub),
    fn init(opts: GrpcClientOptions): GrpcClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerStub(_: auto, alloc: std.mem.Allocator, serviceName: string, methodName: string): !void;
    fn recordInvocation(_: auto, serviceName: string, methodName: string): bool;
}

export enum UploadState {
    Init = 0,
    SessionStarted = 1,
    Uploading = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5
}

export class ResumableUploadConfig {
    bucket: string,
    objectName: string,
    contentType: string,
    totalSize: u64?,
    chunkSize: usize,
    origin: string,
    predefinedAcl: string,
    kmsKeyName: string,
    ifGenerationMatch: i64?,
    ifMetagenerationMatch: i64?,
    maxRetries: u32,
}

export fn alignChunkSize(requested: usize): usize;
export fn formatContentRange(alloc: std.mem.Allocator, start: u64, endInclusive: u64, totalSize: u64?): ![]u8;
export fn formatStatusQueryRange(alloc: std.mem.Allocator, totalSize: u64?): ![]u8;
export fn parseResumeRangeHeader(header: string): u64?;
export fn buildUploadInitUrl(alloc: std.mem.Allocator, cfg: ResumableUploadConfig, host: string): ![]u8;
export fn crc32c(data: &[]u8): u32;
export class ChunkPlan {
    startOffset: u64,
    endOffsetInclusive: u64,
    length: usize,
    isFinal: bool,
}

export class ResumableUploadSession {
    config: ResumableUploadConfig,
    state: UploadState,
    uploadUri: string,
    committedOffset: u64,
    chunkSize: usize,
    retriesUsed: u32,
    runningCrc32c: u32,
    fn init(cfg: ResumableUploadConfig): ResumableUploadSession;
    fn onSessionCreated(_: auto, locationUri: string);
    fn nextChunkPlan(totalBytes: u64): ChunkPlan?;
    fn handleChunkResponse(_: auto, httpStatus: u16, rangeHeader: string, chunkLen: usize): bool;
    fn cancel(_: auto);
}

export enum ObsSeverity {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3
}

export fn obsSeverityName(s: ObsSeverity): string;
export class TraceContext {
    version: u8,
    traceId: string,
    spanId: string,
    traceFlags: u8,
    valid: bool,
    fn isSampled(): bool;
    fn formatTraceparent(alloc: std.mem.Allocator): ![]u8;
}

export fn parseTraceparent(header: string): TraceContext;
export class SpanAttr {
    key: string,
    value: string,
}

export class SpanRecord {
    name: string,
    rpcSystem: string,
    rpcService: string,
    rpcMethod: string,
    serverAddress: string,
    serverPort: u16,
    statusCode: Status,
    startTimeMs: u64,
    endTimeMs: u64,
    ended: bool,
    errorMessage: string,
    attemptNumber: u32,
    attrs: std.ArrayListUnmanaged(SpanAttr),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn durationMs(): u64;
}

export class TracerHelper {
    enabled: bool,
    spans: std.ArrayListUnmanaged(SpanRecord),
    fn init(enabled: bool): TracerHelper;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn startRpcSpan(_: auto, alloc: std.mem.Allocator, service: string, method: string, host: string, port: u16, nowMs: u64): !usize;
    fn addSpanAttr(_: auto, alloc: std.mem.Allocator, spanIdx: usize, key: string, value: string): !void;
    fn endSpan(_: auto, spanIdx: usize, status: Status, errMsg: string, nowMs: u64);
}

export class ObsLogRecord {
    severity: ObsSeverity,
    subsystem: string,
    event: string,
    rpcService: string,
    rpcMethod: string,
    status: Status,
    traceId: string,
    message: string,
}

export class GaxLogger {
    minSeverity: ObsSeverity,
    enabled: bool,
    records: std.ArrayListUnmanaged(ObsLogRecord),
    fn init(enabled: bool, minSeverity: ObsSeverity): GaxLogger;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn log(_: auto, alloc: std.mem.Allocator, rec: ObsLogRecord): !void;
}

export fn isSensitiveHeader(key: string): bool;
export fn redactHeaderValue(key: string, value: string): string;
export fn otelErrorType(code: Status): string;
export class CelExpr {
    expression: string,
    title: string,
    description: string,
    location: string,
}

export class IamBinding {
    role: string,
    members: std.ArrayListUnmanaged(string),
    condition: CelExpr?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addMember(_: auto, alloc: std.mem.Allocator, member: string): !void;
    fn hasMember(member: string): bool;
}

export class IamPolicy {
    version: i32,
    etag: string,
    bindings: std.ArrayListUnmanaged(IamBinding),
    fn init(version: i32, etag: string): IamPolicy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addBinding(_: auto, alloc: std.mem.Allocator, binding: IamBinding): !void;
    fn hasRole(role: string, member: string): bool;
}

export class CloudLocation {
    name: string,
    locationId: string,
    displayName: string,
    labelsCount: usize,
}

export class LocationsClient {
    locations: std.ArrayListUnmanaged(CloudLocation),
    fn init(): LocationsClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerLocation(_: auto, alloc: std.mem.Allocator, loc: CloudLocation): !void;
    fn getLocation(name: string): CloudLocation?;
    fn listLocationsForProject(alloc: std.mem.Allocator, projectPrefix: string): !std.ArrayListUnmanaged(CloudLocation);
}

export class RuntimeCapabilities {
    isNativeCp: bool,
    supportsHttp2: bool,
    supportsMtls: bool,
    supportsStreaming: bool,
    supportsCompression: bool,
}

export fn detectCapabilities(): RuntimeCapabilities;
export fn camelToSnakeCase(alloc: std.mem.Allocator, input: string): ![]u8;
export fn snakeToCamelCase(alloc: std.mem.Allocator, input: string): ![]u8;
export fn normalizeHeaderKey(alloc: std.mem.Allocator, key: string): ![]u8;
export class DebugInfoDetail {
    stackEntries: std.ArrayListUnmanaged(string),
    detail: string,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PreconditionViolation {
    violationType: string,
    subject: string,
    description: string,
}

export class RequestInfoDetail {
    requestId: string,
    servingData: string,
}

export class LocalizedMessageDetail {
    locale: string,
    message: string,
}

export class RpcStatusMessage {
    code: Status,
    message: string,
    errorInfoReason: string,
    errorInfoDomain: string,
    retryDelaySeconds: i64,
    retryDelayNanos: i32,
    requestId: string,
    servingData: string,
    localizedLocale: string,
    localizedMessage: string,
    fieldViolations: std.ArrayListUnmanaged(FieldViolation),
    quotaViolations: std.ArrayListUnmanaged(QuotaViolation),
    preconditionViolations: std.ArrayListUnmanaged(PreconditionViolation),
    helpLinks: std.ArrayListUnmanaged(HelpLink),
    resourceInfo: ResourceInfoDetail?,
    rawDetailTypeUrls: std.ArrayListUnmanaged(string),
    fn init(code: Status, message: string): RpcStatusMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn retryDelayMillis(): u64;
    fn encodeProtobuf(alloc: std.mem.Allocator): ![]u8;
    fn encodeDetailsBinBase64(alloc: std.mem.Allocator): ![]u8;
    fn toGoogleError(alloc: std.mem.Allocator): !GoogleError;
}

export fn decodeRpcStatusProtobuf(alloc: std.mem.Allocator, data: &[]u8): !RpcStatusMessage;
export fn decodeStatusDetailsBin(alloc: std.mem.Allocator, b64: string): !RpcStatusMessage;
export enum ErrorCategory {
    None = 0,
    ClientError = 1,
    ServerError = 2,
    AuthError = 3,
    QuotaError = 4,
    NetworkError = 5,
    TimeoutError = 6,
    CancelledError = 7
}

export fn classifyGrpcError(code: Status): ErrorCategory;
export class RestErrorEnvelope {
    httpCode: u16,
    grpcStatus: Status,
    message: string,
    reason: string,
    domain: string,
}

export fn parseRestErrorJson(jsonBody: string): RestErrorEnvelope;
export fn formatRestErrorJson(alloc: std.mem.Allocator, code: Status, message: string, reason: string): ![]u8;
export class MetadataEntry {
    key: string,
    value: string,
    isBinary: bool,
}

export class MetadataMap {
    entries: std.ArrayListUnmanaged(MetadataEntry),
    fn init(): MetadataMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, key: string, value: string): !void;
    fn set(_: auto, alloc: std.mem.Allocator, key: string, value: string): !void;
    fn getFirst(key: string): string?;
    fn remove(_: auto, key: string): usize;
    fn mergeFrom(_: auto, alloc: std.mem.Allocator, other: MetadataMap): !void;
    fn count(): usize;
}

export class OAuth2Token {
    accessToken: string,
    tokenType: string,
    expiresAtMs: u64,
    universeDomain: string,
    quotaProjectId: string,
    fn isValidAt(nowMs: u64, skewMs: u64): bool;
    fn formatAuthHeader(alloc: std.mem.Allocator): ![]u8;
}

export enum CredentialKind {
    None = 0,
    OAuth2Bearer = 1,
    ApiKey = 2,
    MtlsCertificate = 3,
    ExternalAccount = 4
}

export class CredentialsProvider {
    kind: CredentialKind,
    cachedToken: OAuth2Token,
    apiKey: string,
    clientUniverseDomain: string,
    quotaProjectId: string,
    refreshCount: u64,
    fn withToken(token: OAuth2Token, clientUniverse: string): CredentialsProvider;
    fn withApiKey(apiKey: string, quotaProjectId: string): CredentialsProvider;
    fn validateUniverseDomain(): bool;
    fn applyToMetadata(_: auto, alloc: std.mem.Allocator, md: &mut MetadataMap, nowMs: u64): !bool;
    fn updateToken(_: auto, newToken: OAuth2Token);
}

export enum MtlsEndpointMode {
    Never = 0,
    Auto = 1,
    Always = 2
}

export fn parseMtlsMode(raw: string): MtlsEndpointMode;
export fn shouldUseMtlsEndpoint(mode: MtlsEndpointMode, hasClientCert: bool, isCustomEndpoint: bool): bool;
export class GrpcChannelOptions {
    maxReceiveMessageLength: i64,
    maxSendMessageLength: i64,
    keepaliveTimeMs: u32,
    keepaliveTimeoutMs: u32,
    keepalivePermitWithoutCalls: bool,
    initialReconnectBackoffMs: u32,
    maxReconnectBackoffMs: u32,
    enableRetries: bool,
    primaryUserAgent: string,
}

export fn parseGrpcDurationMs(raw: string): u64?;
export class ServiceConfigRetryPolicy {
    maxAttempts: u32,
    initialBackoffMs: u64,
    maxBackoffMs: u64,
    backoffMultiplier: f64,
    retryableCodes: std.ArrayListUnmanaged(Status),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toBackoffSettings(): BackoffSettings;
    fn isRetryable(code: Status): bool;
}

export fn buildRetryPolicyFromNames(alloc: std.mem.Allocator, maxAttempts: u32, initialBackoff: string, maxBackoff: string, multiplier: f64, codesCsv: string): !ServiceConfigRetryPolicy;
export enum ProtoFieldKind {
    Varint = 0,
    Fixed64 = 1,
    Bytes = 2,
    Fixed32 = 5
}

export class ProtoField {
    fieldNumber: u32,
    kind: ProtoFieldKind,
    varintVal: u64,
    fixed64Val: u64,
    fixed32Val: u32,
    bytesVal: &[]u8,
}

export class ProtoMessage {
    fields: std.ArrayListUnmanaged(ProtoField),
    fn init(): ProtoMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addVarint(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: u64): !void;
    fn addBool(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: bool): !void;
    fn addBytes(_: auto, alloc: std.mem.Allocator, fieldNum: u32, data: &[]u8): !void;
    fn addString(_: auto, alloc: std.mem.Allocator, fieldNum: u32, s: string): !void;
    fn addFixed32(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: u32): !void;
    fn addFixed64(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: u64): !void;
    fn addDouble(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: f64): !void;
    fn addFloat(_: auto, alloc: std.mem.Allocator, fieldNum: u32, v: f32): !void;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !ProtoMessage;
    fn getFirstVarint(fieldNum: u32): u64?;
    fn getFirstBytes(fieldNum: u32): (&[]u8)?;
}

export class ProtoDuration {
    seconds: i64,
    nanos: i32,
    fn formatJson(alloc: std.mem.Allocator): ![]u8;
    fn parseJson(raw: string): ProtoDuration?;
}

export class ProtoFieldMask {
    paths: std.ArrayListUnmanaged(string),
    fn init(): ProtoFieldMask;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseCommaList(_: auto, alloc: std.mem.Allocator, csv: string): !void;
    fn formatCommaList(alloc: std.mem.Allocator): ![]u8;
    fn contains(path: string): bool;
}

export class ProtoTimestamp {
    seconds: i64,
    nanos: i32,
    fn toUnixMillis(): i64;
    fn fromUnixMillis(ms: i64): ProtoTimestamp;
}

export class HttpRuleMatcher {
    rules: std.ArrayListUnmanaged(HttpRule),
    fn init(): HttpRuleMatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: HttpRule): !void;
    fn matchFirst(alloc: std.mem.Allocator, fields: &[]KeyValueParam): !TranscodedRequest?;
}

export class FallbackHttpRequest {
    method: string,
    fullUrl: []u8,
    contentType: string,
    bodyJson: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildFallbackRestRequest(alloc: std.mem.Allocator, baseEndpoint: string, rule: HttpRule, fields: &[]KeyValueParam, rawBodyJson: string): !FallbackHttpRequest?;
export fn parseRetryAfterMs(headerVal: string): u64?;
export fn encodeFieldsAsJsonObject(alloc: std.mem.Allocator, fields: &[]KeyValueParam): ![]u8;
export class FallbackHttpResponse {
    httpStatus: u16,
    grpcStatus: Status,
    isOk: bool,
    body: string,
    retryAfterMs: u64?,
}

export fn interpretFallbackResponse(httpStatus: u16, body: string, retryAfterHeader: string): FallbackHttpResponse;
export fn appendQueryParam(alloc: std.mem.Allocator, url: string, key: string, value: string): ![]u8;
export enum GoogUploadStatus {
    Active = 0,
    Final = 1,
    Cancelled = 2,
    Unknown = 3
}

export fn parseGoogUploadStatus(raw: string): GoogUploadStatus;
export fn encodeCrc32cBase64(alloc: std.mem.Allocator, crcVal: u32): ![]u8;
export fn decodeCrc32cBase64(alloc: std.mem.Allocator, b64: string): !u32?;
export class GoogHashHeader {
    crc32cB64: string,
    md5B64: string,
}

export fn parseGoogHashHeader(header: string): GoogHashHeader;
export fn formatGoogHashHeader(alloc: std.mem.Allocator, crc32cB64: string, md5B64: string): ![]u8;
export fn verifyPayloadCrc32c(alloc: std.mem.Allocator, payload: &[]u8, serverHashHeader: string): !bool;
export class UploadCheckpoint {
    uploadUri: string,
    bucket: string,
    objectName: string,
    committedOffset: u64,
    totalSize: u64,
    chunkSize: usize,
    crc32cAccum: u32,
    fn serialize(alloc: std.mem.Allocator): ![]u8;
    fn parse(raw: string): UploadCheckpoint;
}

export class ResumableByteSource {
    data: &[]u8,
    contentType: string,
    fn init(data: &[]u8, contentType: string): ResumableByteSource;
    fn totalSize(): u64;
    fn readSlice(offset: u64, maxLen: usize): &[]u8;
    fn fullCrc32c(): u32;
}

export fn buildStartSessionHeaders(alloc: std.mem.Allocator, cfg: ResumableUploadConfig): !std.ArrayListUnmanaged(KeyValueParam);
export fn buildMultipartRelatedBody(alloc: std.mem.Allocator, boundary: string, metadataJson: string, contentType: string, mediaBytes: &[]u8): ![]u8;
export class ResumableUploadDriver {
    config: ResumableUploadConfig,
    state: UploadState,
    uploadUri: string,
    offset: u64,
    chunkSize: usize,
    chunksSent: u64,
    bytesUploaded: u64,
    retryCount: u32,
    lastStatusCode: u16,
    fn init(cfg: ResumableUploadConfig): ResumableUploadDriver;
    fn restoreFromCheckpoint(_: auto, cp: UploadCheckpoint);
    fn snapshotCheckpoint(totalSize: u64, crcVal: u32): UploadCheckpoint;
    fn prepareNextChunk(alloc: std.mem.Allocator, src: ResumableByteSource): !([]u8)?;
    fn applyChunkResponse(_: auto, httpStatus: u16, rangeHeader: string, chunkLen: usize): bool;
    fn retryBackoffMs(): u64;
    fn buildProbeRangeHeader(alloc: std.mem.Allocator, totalSize: u64?): ![]u8;
}

export class GrpcFrame {
    flags: u8,
    compressed: bool,
    isTrailer: bool,
    payload: &[]u8,
    bytesConsumed: usize,
}

export fn encodeGrpcFrame(alloc: std.mem.Allocator, payload: &[]u8, compressed: bool): ![]u8;
export fn encodeGrpcWebTrailerFrame(alloc: std.mem.Allocator, trailers: &[]KeyValueParam): ![]u8;
export fn readGrpcFrame(data: &[]u8): GrpcFrame?;
export class GrpcFrameStreamDecoder {
    buffer: std.ArrayListUnmanaged(u8),
    framesDecoded: u64,
    maxMessageLength: usize,
    fn init(maxMessageLength: usize): GrpcFrameStreamDecoder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn popFrame(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn bufferedBytes(): usize;
}

export class GrpcTrailers {
    status: Status,
    message: []u8,
    statusDetailsBin: string,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseGrpcWebTrailers(alloc: std.mem.Allocator, payload: &[]u8): !GrpcTrailers;
export fn formatGrpcTimeout(alloc: std.mem.Allocator, timeoutMs: u64): ![]u8;
export fn parseGrpcTimeoutMs(raw: string): u64?;
export fn encodeGrpcMessage(alloc: std.mem.Allocator, msg: string): ![]u8;
export class TraceStateEntry {
    key: string,
    value: string,
}

export class TraceState {
    entries: std.ArrayListUnmanaged(TraceStateEntry),
    fn init(): TraceState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parse(alloc: std.mem.Allocator, raw: string): !TraceState;
    fn get(key: string): string?;
    fn set(_: auto, alloc: std.mem.Allocator, key: string, value: string): !void;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class CloudTraceContext {
    traceId: string,
    spanIdDecimal: u64,
    sampled: bool,
    valid: bool,
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn parseCloudTraceContext(raw: string): CloudTraceContext;
export fn formatCloudLogJson(alloc: std.mem.Allocator, severity: ObsSeverity, projectId: string, traceCtx: TraceContext, rpcService: string, rpcMethod: string, status: Status, durationMs: u64, message: string): ![]u8;
export class RpcLatencyHistogram {
    buckets: [13]u64,
    count: u64,
    sumMs: u64,
    minMs: u64,
    maxMs: u64,
    fn init(): RpcLatencyHistogram;
    fn observe(_: auto, latencyMs: u64);
    fn meanMs(): f64;
    fn percentileBoundMs(p: f64): u64;
}

export class TraceSampler {
    maxPerSecond: u32,
    windowStartMs: u64,
    emittedInWindow: u32,
    totalSampled: u64,
    totalDropped: u64,
    fn init(maxPerSecond: u32): TraceSampler;
    fn shouldSample(_: auto, nowMs: u64): bool;
}

export enum OperationScope {
    Standard = 0,
    Global = 1,
    Regional = 2,
    Zonal = 3
}

export class ParsedOperationPath {
    scope: OperationScope,
    project: string,
    location: string,
    operationId: string,
}

export fn parseOperationName(name: string): ParsedOperationPath;
export fn matchesOperationFilter(op: LongRunningOperation, filter: string): bool;
export class OperationProgress {
    percentComplete: u8,
    elapsedMs: u64,
    estimatedRemainingMs: u64?,
}

export fn estimateOperationProgress(startedAtMs: u64, nowMs: u64, percentComplete: u8): OperationProgress;
export class BatchOperationTracker {
    pollers: std.ArrayListUnmanaged(OperationPoller),
    fn init(): BatchOperationTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn track(_: auto, alloc: std.mem.Allocator, op: LongRunningOperation, backoff: BackoffSettings, nowMs: u64): !usize;
    fn updateByName(_: auto, op: LongRunningOperation): bool;
    fn pendingCount(): usize;
    fn succeededCount(): usize;
    fn failedCount(): usize;
    fn allDone(): bool;
}

export class RetryCodeGroup {
    name: string,
    codes: std.ArrayListUnmanaged(Status),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn contains(code: Status): bool;
}

export class RetryParamPreset {
    name: string,
    backoff: BackoffSettings,
}

export class MethodPolicySpec {
    methodName: string,
    timeoutMillis: u64,
    retryCodesName: string,
    retryParamsName: string,
    hasBundling: bool,
    bundling: BundleOptions,
}

export class InterfaceConfig {
    serviceName: string,
    retryCodeGroups: std.ArrayListUnmanaged(RetryCodeGroup),
    retryParamPresets: std.ArrayListUnmanaged(RetryParamPreset),
    methods: std.ArrayListUnmanaged(MethodPolicySpec),
    fn init(serviceName: string): InterfaceConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRetryCodeGroup(_: auto, alloc: std.mem.Allocator, name: string, codesCsv: string): !void;
    fn addRetryParamPreset(_: auto, alloc: std.mem.Allocator, name: string, backoff: BackoffSettings): !void;
    fn addMethod(_: auto, alloc: std.mem.Allocator, spec: MethodPolicySpec): !void;
    fn findRetryCodeGroup(name: string): RetryCodeGroup?;
    fn findRetryParamPreset(name: string): RetryParamPreset?;
    fn constructSettings(alloc: std.mem.Allocator): !ClientSettingsMap;
}

export fn createStandardInterfaceConfig(alloc: std.mem.Allocator, serviceName: string): !InterfaceConfig;
export class ApiClientToken {
    name: string,
    version: string,
}

export class ApiClientHeaderBuilder {
    tokens: std.ArrayListUnmanaged(ApiClientToken),
    fn init(): ApiClientHeaderBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, name: string, version: string): !void;
    fn build(alloc: std.mem.Allocator): ![]u8;
}

export fn validateBackoffSettings(b: BackoffSettings): string?;
export fn validateBundleOptions(b: BundleOptions): string?;
export fn computeCallDeadlineMs(nowMs: u64, settings: CallSettings, overrideTimeoutMs: u64?): u64;
export fn normalizeRpcMethodName(alloc: std.mem.Allocator, methodName: string): ![]u8;
export enum AuditLogType {
    LogTypeUnspecified = 0,
    AdminRead = 1,
    DataWrite = 2,
    DataRead = 3
}

export class AuditLogConfig {
    logType: AuditLogType,
    exemptedMembers: std.ArrayListUnmanaged(string),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isExempted(member: string): bool;
}

export class RolePermissionDef {
    role: string,
    permission: string,
}

export class SetPolicyOutcome {
    status: Status,
    newEtag: string,
    errorMessage: string,
}

export class ResourcePolicyRecord {
    resource: string,
    policy: IamPolicy,
    revision: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class IamPolicyManager {
    records: std.ArrayListUnmanaged(ResourcePolicyRecord),
    rolePerms: std.ArrayListUnmanaged(RolePermissionDef),
    auditConfigs: std.ArrayListUnmanaged(AuditLogConfig),
    fn init(): IamPolicyManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn defineRolePermission(_: auto, alloc: std.mem.Allocator, role: string, permission: string): !void;
    fn addAuditConfig(_: auto, alloc: std.mem.Allocator, cfg: AuditLogConfig): !void;
    fn findRecordIndex(resource: string): usize?;
    fn getIamPolicy(resource: string): IamPolicy?;
    fn setIamPolicy(_: auto, alloc: std.mem.Allocator, resource: string, newPolicy: IamPolicy): !SetPolicyOutcome;
    fn testIamPermissions(alloc: std.mem.Allocator, resource: string, member: string, requested: &[]string): !std.ArrayListUnmanaged(string);
    fn memberHasPermission(pol: IamPolicy, member: string, permission: string): bool;
    fn isValidPrincipal(member: string): bool;
}

export class PolicyDiffSummary {
    addedRoles: usize,
    removedRoles: usize,
    versionChanged: bool,
}

export fn diffIamPolicies(oldPol: IamPolicy, newPol: IamPolicy): PolicyDiffSummary;
export enum LocationTier {
    MultiRegion = 0,
    Region = 1,
    Zone = 2,
    Global = 3
}

export fn classifyLocationTier(locationId: string): LocationTier;
export fn zoneToRegion(zoneId: string): string;
export class LocationLabel {
    key: string,
    value: string,
}

export class EnrichedLocation {
    base: CloudLocation,
    labels: std.ArrayListUnmanaged(LocationLabel),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addLabel(_: auto, alloc: std.mem.Allocator, k: string, v: string): !void;
    fn getLabel(k: string): string?;
}

export class ListLocationsPage {
    locations: std.ArrayListUnmanaged(CloudLocation),
    nextPageToken: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LocationsManager {
    entries: std.ArrayListUnmanaged(EnrichedLocation),
    fn init(): LocationsManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addLocation(_: auto, alloc: std.mem.Allocator, loc: EnrichedLocation): !void;
    fn getLocation(name: string): CloudLocation?;
    fn listLocations(alloc: std.mem.Allocator, projectName: string, filter: string, pageSize: usize, pageToken: string): !ListLocationsPage;
}

export fn formatLocationName(alloc: std.mem.Allocator, project: string, locationId: string): ![]u8;
export class ServerStreamSession {
    state: StreamState,
    resumeToken: string,
    messagesReceived: u64,
    reconnectCount: u32,
    maxReconnects: u32,
    lastStatus: Status,
    frameDecoder: GrpcFrameStreamDecoder,
    fn init(maxReconnects: u32): ServerStreamSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onBytes(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn nextMessage(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn updateResumeToken(_: auto, token: string);
    fn onStreamError(_: auto, code: Status): bool;
    fn finish(_: auto);
}

export class ClientStreamSession {
    state: StreamState,
    maxPendingFrames: usize,
    encodedFrames: std.ArrayListUnmanaged([]u8),
    totalBytesQueued: u64,
    totalFramesSent: u64,
    fn init(maxPendingFrames: usize): ClientStreamSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasWriteCredit(): bool;
    fn sendPayload(_: auto, alloc: std.mem.Allocator, payload: &[]u8, compressed: bool): !bool;
    fn drainNextFrame(_: auto): ([]u8)?;
    fn halfClose(_: auto);
}

export class BidiStreamSession {
    clientSide: ClientStreamSession,
    serverSide: ServerStreamSession,
    fn init(maxPendingFrames: usize, maxReconnects: u32): BidiStreamSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn write(_: auto, alloc: std.mem.Allocator, payload: &[]u8): !bool;
    fn feedInbound(_: auto, alloc: std.mem.Allocator, wireBytes: &[]u8): !void;
    fn readInbound(_: auto, alloc: std.mem.Allocator): !([]u8)?;
}

export class RestChunkedArrayStream {
    arrayParser: StreamArrayParser,
    totalDecodedBytes: u64,
    done: bool,
    fn init(): RestChunkedArrayStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feedChunkedBody(_: auto, alloc: std.mem.Allocator, raw: &[]u8): !std.ArrayListUnmanaged([]u8);
}

export enum FallbackContentType {
    Protobuf = 0,
    Json = 1,
    GrpcWebProto = 2,
    GrpcWebText = 3
}

export fn contentTypeHeaderValue(ct: FallbackContentType): string;
export fn parseContentType(header: string): FallbackContentType;
export class FallbackMethodDef {
    serviceName: string,
    methodName: string,
    httpRule: HttpRule,
    isServerStreaming: bool,
    isClientStreaming: bool,
    totalCalls: u64,
    totalErrors: u64,
}

export class FallbackStubRegistry {
    endpoint: string,
    port: u16,
    mode: TransportMode,
    methods: std.ArrayListUnmanaged(FallbackMethodDef),
    fn init(endpoint: string, port: u16, mode: TransportMode): FallbackStubRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerMethod(_: auto, alloc: std.mem.Allocator, def: FallbackMethodDef): !void;
    fn findMethod(serviceName: string, methodName: string): usize?;
    fn prepareCall(_: auto, alloc: std.mem.Allocator, serviceName: string, methodName: string, fields: &[]KeyValueParam, bodyJson: string): !FallbackHttpRequest?;
    fn recordError(_: auto, serviceName: string, methodName: string);
}

export enum CircuitState {
    Closed = 0,
    Open = 1,
    HalfOpen = 2
}

export class EndpointHealthTracker {
    state: CircuitState,
    consecutiveFailures: u32,
    failureThreshold: u32,
    openDurationMs: u64,
    openedAtMs: u64,
    totalSuccesses: u64,
    totalFailures: u64,
    fn init(failureThreshold: u32, openDurationMs: u64): EndpointHealthTracker;
    fn allowRequest(_: auto, nowMs: u64): bool;
    fn onSuccess(_: auto);
    fn onFailure(_: auto, status: Status, nowMs: u64);
}

export class Proto3JsonOptions {
    longsAsStrings: bool,
    enumsAsStrings: bool,
    bytesAsBase64: bool,
    emitDefaults: bool,
    useProtoNames: bool,
    ignoreUnknownFields: bool,
}

export enum P3Kind {
    Null = 0,
    Bool = 1,
    Int32 = 2,
    UInt32 = 3,
    Int64 = 4,
    UInt64 = 5,
    Float64 = 6,
    String = 7,
    Bytes = 8,
    EnumVal = 9,
    RawJson = 10
}

export class P3Field {
    protoName: string,
    kind: P3Kind,
    boolVal: bool,
    i64Val: i64,
    u64Val: u64,
    f64Val: f64,
    strVal: string,
    bytesVal: &[]u8,
    enumName: string,
    enumNumber: i32,
    fn isDefaultValue(): bool;
}

export class Proto3JsonObject {
    fields: std.ArrayListUnmanaged(P3Field),
    fn init(): Proto3JsonObject;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setBool(_: auto, alloc: std.mem.Allocator, protoName: string, v: bool): !void;
    fn setInt32(_: auto, alloc: std.mem.Allocator, protoName: string, v: i32): !void;
    fn setUInt32(_: auto, alloc: std.mem.Allocator, protoName: string, v: u32): !void;
    fn setInt64(_: auto, alloc: std.mem.Allocator, protoName: string, v: i64): !void;
    fn setUInt64(_: auto, alloc: std.mem.Allocator, protoName: string, v: u64): !void;
    fn setFloat64(_: auto, alloc: std.mem.Allocator, protoName: string, v: f64): !void;
    fn setString(_: auto, alloc: std.mem.Allocator, protoName: string, v: string): !void;
    fn setBytes(_: auto, alloc: std.mem.Allocator, protoName: string, v: &[]u8): !void;
    fn setEnum(_: auto, alloc: std.mem.Allocator, protoName: string, enumName: string, enumNum: i32): !void;
    fn setRawJson(_: auto, alloc: std.mem.Allocator, protoName: string, rawJson: string): !void;
    fn findField(alloc: std.mem.Allocator, name: string): !P3Field?;
    fn stringify(alloc: std.mem.Allocator, opts: Proto3JsonOptions): ![]u8;
}

export fn parseProto3Int64(raw: string): i64?;
export fn parseProto3UInt64(raw: string): u64?;
export fn parseProto3Bytes(alloc: std.mem.Allocator, b64Raw: string): ![]u8;
export fn parseProto3Float64(raw: string): f64?;
export fn jsonNameToProtoName(alloc: std.mem.Allocator, jsonKey: string): ![]u8;
export enum ApiCallKind {
    Normal = 0,
    Paged = 1,
    Bundled = 2,
    LongRunning = 3,
    ServerStreaming = 4,
    ClientStreaming = 5,
    BidiStreaming = 6
}

export class ApiCallRequest {
    serviceName: string,
    methodName: string,
    kind: ApiCallKind,
    payload: string,
    routingParams: &[]KeyValueParam,
    settingsOverride: CallSettings?,
}

export class AttemptResult {
    status: Status,
    responsePayload: string,
    errorMessage: string,
    serverRetryDelayMs: u64?,
    latencyMs: u64,
}

export class ApiCallOutcome {
    status: Status,
    responsePayload: string,
    errorMessage: string,
    attemptsMade: u32,
    totalLatencyMs: u64,
    totalBackoffMs: u64,
    circuitRejected: bool,
    authRejected: bool,
    routingHeaderSent: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
}

export class ApiCallPipeline {
    endpoint: string,
    port: u16,
    defaultSettings: CallSettings,
    health: EndpointHealthTracker,
    tracer: TracerHelper,
    logger: GaxLogger,
    latencyHist: RpcLatencyHistogram,
    nextCallId: u64,
    totalCalls: u64,
    totalFailures: u64,
    fn init(endpoint: string, port: u16, defaultSettings: CallSettings): ApiCallPipeline;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn executeWithAttempts(_: auto, alloc: std.mem.Allocator, req: ApiCallRequest, creds: &mut CredentialsProvider, attempts: &[]AttemptResult, startNowMs: u64): !ApiCallOutcome;
    fn successRate(): f64;
}

export fn isValidProjectId(id: string): bool;
export fn isValidGcsBucketName(name: string): bool;
export class GcsUri {
    bucket: string,
    objectName: string,
    valid: bool,
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn parseGcsUri(raw: string): GcsUri;
export class BigQueryTableRef {
    projectId: string,
    datasetId: string,
    tableId: string,
    valid: bool,
    fn formatStandardSql(alloc: std.mem.Allocator): ![]u8;
}

export fn parseBigQueryTableRef(raw: string): BigQueryTableRef;
export class NamedResourcePattern {
    patternId: string,
    template: PathTemplate,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PatternMatchResult {
    patternId: string,
    bindings: std.ArrayListUnmanaged(PathBinding),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(name: string): string?;
}

export class MultiPatternResourceMatcher {
    resourceType: string,
    patterns: std.ArrayListUnmanaged(NamedResourcePattern),
    fn init(resourceType: string): MultiPatternResourceMatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addPattern(_: auto, alloc: std.mem.Allocator, patternId: string, templateStr: string): !void;
    fn matchAny(alloc: std.mem.Allocator, resourceName: string): !PatternMatchResult?;
}

export fn formatPubSubTopic(alloc: std.mem.Allocator, project: string, topic: string): ![]u8;
export fn formatKmsCryptoKey(alloc: std.mem.Allocator, project: string, location: string, keyRing: string, cryptoKey: string): ![]u8;
export fn formatSpannerDatabase(alloc: std.mem.Allocator, project: string, instance: string, database: string): ![]u8;
export class RoutingParameterRule {
    field: string,
    pathTemplate: string,
    headerKey: string,
}

export class RoutingExtractionResult {
    params: std.ArrayListUnmanaged(KeyValueParam),
    encodedHeader: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn matchRoutingTemplate(fieldValue: string, pathTemplate: string): KeyValueParam?;
export class DynamicRoutingExtractor {
    rules: std.ArrayListUnmanaged(RoutingParameterRule),
    fn init(): DynamicRoutingExtractor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: RoutingParameterRule): !void;
    fn extract(alloc: std.mem.Allocator, requestFields: &[]KeyValueParam): !RoutingExtractionResult;
}

export fn parseQueryString(alloc: std.mem.Allocator, qsIn: string): !std.ArrayListUnmanaged(KeyValueParam);
export fn encodeQueryString(alloc: std.mem.Allocator, params: &[]KeyValueParam): ![]u8;
export class PageCursorToken {
    version: u32,
    offset: u64,
    pageSize: u32,
    valid: bool,
}

export fn encodePageCursor(alloc: std.mem.Allocator, offset: u64, pageSize: u32): ![]u8;
export fn decodePageCursor(alloc: std.mem.Allocator, tokenB64: string): !PageCursorToken;
export class DeduplicatingPageMerger {
    items: std.ArrayListUnmanaged(string),
    duplicatesSkipped: usize,
    pagesMerged: usize,
    maxItems: usize,
    fn init(maxItems: usize): DeduplicatingPageMerger;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn contains(item: string): bool;
    fn mergePage(_: auto, alloc: std.mem.Allocator, pageItems: &[]string): !usize;
}

export class PagePrefetchBuffer {
    queuedItems: std.ArrayListUnmanaged(string),
    prefetchThreshold: usize,
    exhausted: bool,
    totalConsumed: u64,
    fn init(prefetchThreshold: usize): PagePrefetchBuffer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushBatch(_: auto, alloc: std.mem.Allocator, batch: &[]string, isLastPage: bool): !void;
    fn needsPrefetch(): bool;
    fn popNext(_: auto): string?;
    fn bufferedCount(): usize;
}

export class PaginationMetrics {
    pagesFetched: u64,
    itemsReturned: u64,
    emptyPages: u64,
    totalLatencyMs: u64,
    fn recordPage(_: auto, itemCount: usize, latencyMs: u64);
    fn avgItemsPerPage(): f64;
}

export enum LimitExceededBehavior {
    Block = 0,
    ThrowException = 1,
    Ignore = 2
}

export class FlowController {
    maxOutstandingElements: usize,
    maxOutstandingBytes: usize,
    behavior: LimitExceededBehavior,
    currentElements: usize,
    currentBytes: usize,
    rejectedCount: u64,
    peakElements: usize,
    peakBytes: usize,
    fn init(maxElements: usize, maxBytes: usize, behavior: LimitExceededBehavior): FlowController;
    fn tryAcquire(_: auto, elements: usize, bytes: usize): bool;
    fn release(_: auto, elements: usize, bytes: usize);
    fn utilizationPercent(): f64;
}

export fn estimateVarintSize(vIn: u64): usize;
export fn estimateBytesFieldSize(fieldNumber: u32, payloadLen: usize): usize;
export class SubresponseOutcome {
    callerId: u64,
    status: Status,
    responseId: string,
    errorMessage: string,
}

export class SubresponseRouter {
    outcomes: std.ArrayListUnmanaged(SubresponseOutcome),
    fn init(): SubresponseRouter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordOk(_: auto, alloc: std.mem.Allocator, callerId: u64, responseId: string): !void;
    fn recordError(_: auto, alloc: std.mem.Allocator, callerId: u64, status: Status, errMsg: string): !void;
    fn succeededCount(): usize;
    fn failedCount(): usize;
    fn hasPartialFailure(): bool;
}

export enum FieldCardinality {
    Optional = 1,
    Required = 2,
    Repeated = 3
}

export enum ProtoType {
    Double = 1,
    Float = 2,
    Int64 = 3,
    UInt64 = 4,
    Int32 = 5,
    Fixed64 = 6,
    Fixed32 = 7,
    Bool = 8,
    String = 9,
    Message = 11,
    Bytes = 12,
    UInt32 = 13,
    Enum = 14,
    SFixed32 = 15,
    SFixed64 = 16,
    SInt32 = 17,
    SInt64 = 18
}

export class ProtoFieldDesc {
    name: string,
    jsonName: string,
    number: u32,
    fieldType: ProtoType,
    cardinality: FieldCardinality,
    typeName: string,
    isOneof: bool,
    oneofName: string,
}

export class ProtoMessageDesc {
    fullName: string,
    fields: std.ArrayListUnmanaged(ProtoFieldDesc),
    fn init(fullName: string): ProtoMessageDesc;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addField(_: auto, alloc: std.mem.Allocator, f: ProtoFieldDesc): !void;
    fn findByNumber(num: u32): ProtoFieldDesc?;
    fn findByName(name: string): ProtoFieldDesc?;
    fn fieldCount(): usize;
}

export class ProtoMethodDesc {
    name: string,
    requestType: string,
    responseType: string,
    clientStreaming: bool,
    serverStreaming: bool,
    httpRule: HttpRule?,
    isLongRunning: bool,
    isDeprecated: bool,
    fn isUnary(): bool;
    fn isBidi(): bool;
}

export class ProtoServiceDesc {
    fullName: string,
    defaultHost: string,
    oauthScopes: std.ArrayListUnmanaged(string),
    methods: std.ArrayListUnmanaged(ProtoMethodDesc),
    fn init(fullName: string, defaultHost: string): ProtoServiceDesc;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addScope(_: auto, alloc: std.mem.Allocator, scope: string): !void;
    fn addMethod(_: auto, alloc: std.mem.Allocator, m: ProtoMethodDesc): !void;
    fn findMethod(name: string): ProtoMethodDesc?;
}

export class ProtoDescriptorPool {
    messages: std.ArrayListUnmanaged(ProtoMessageDesc),
    services: std.ArrayListUnmanaged(ProtoServiceDesc),
    fn init(): ProtoDescriptorPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerMessage(_: auto, alloc: std.mem.Allocator, desc: ProtoMessageDesc): !void;
    fn registerService(_: auto, alloc: std.mem.Allocator, svc: ProtoServiceDesc): !void;
    fn lookupMessage(fullName: string): usize?;
    fn lookupService(fullName: string): usize?;
    fn resolveRpcMethod(fullMethodPath: string): ProtoMethodDesc?;
}

export enum SubchannelState {
    Idle = 0,
    Connecting = 1,
    Ready = 2,
    TransientFailure = 3,
    Shutdown = 4
}

export enum LoadBalancePolicy {
    PickFirst = 0,
    RoundRobin = 1,
    LeastActive = 2
}

export class Subchannel {
    id: u64,
    target: string,
    state: SubchannelState,
    activeStreams: u32,
    maxConcurrentStreams: u32,
    goAwayReceived: bool,
    totalRequests: u64,
    totalErrors: u64,
    fn isAccepting(): bool;
}

export class GrpcChannelPool {
    policy: LoadBalancePolicy,
    subchannels: std.ArrayListUnmanaged(Subchannel),
    rrCursor: usize,
    nextId: u64,
    fn init(policy: LoadBalancePolicy): GrpcChannelPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addSubchannel(_: auto, alloc: std.mem.Allocator, target: string, maxStreams: u32): !u64;
    fn pickSubchannel(_: auto): usize?;
    fn releaseStream(_: auto, idx: usize, failed: bool);
    fn onGoAway(_: auto, idx: usize);
    fn readyCount(): usize;
}

export class GrpcHttp2RequestHeaders {
    path: []u8,
    timeoutHeader: []u8,
    headers: std.ArrayListUnmanaged(KeyValueParam),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(key: string): string?;
}

export fn buildGrpcHttp2Headers(alloc: std.mem.Allocator, authority: string, fullServiceName: string, methodName: string, timeoutMs: u64, userAgent: string, bearerToken: string): !GrpcHttp2RequestHeaders;
export enum AdcSourceKind {
    None = 0,
    EnvCredentialsFile = 1,
    WellKnownUserCreds = 2,
    MetadataServer = 3,
    ExplicitOptions = 4
}

export fn base64UrlEncode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn base64UrlDecode(alloc: std.mem.Allocator, input: string): ![]u8;
export class ServiceAccountInfo {
    projectId: string,
    clientEmail: string,
    privateKeyId: string,
    tokenUri: string,
    universeDomain: string,
}

export class SelfSignedJwtClaims {
    iss: string,
    sub: string,
    aud: string,
    iat: i64,
    exp: i64,
    scope: string,
}

export fn buildJwtSigningInput(alloc: std.mem.Allocator, keyId: string, claims: SelfSignedJwtClaims): ![]u8;
export fn resolveAdcSource(hasExplicitCreds: bool, envCredsPath: string, hasWellKnownFile: bool, onGceMetadata: bool): AdcSourceKind;
export fn buildMetadataTokenUrl(alloc: std.mem.Allocator, serviceAccount: string, scopesCsv: string): ![]u8;
export fn buildMetadataProjectIdUrl(alloc: std.mem.Allocator): ![]u8;
export fn buildImpersonationTokenUrl(alloc: std.mem.Allocator, targetServiceAccount: string, universeDomain: string): ![]u8;
export enum ClientLifecycleState {
    Uninitialized = 0,
    Ready = 1,
    Closing = 2,
    Closed = 3
}

export class RequestIdGenerator {
    state: u64,
    generatedCount: u64,
    fn init(seed: u64): RequestIdGenerator;
    fn nextU64(_: auto): u64;
    fn nextUuid(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class GapicClientBase {
    serviceName: string,
    defaultHost: string,
    options: GrpcClientOptions,
    state: ClientLifecycleState,
    resolvedEndpoint: []u8,
    projectId: string,
    warnings: WarningRegistry,
    reqIds: RequestIdGenerator,
    fn init(serviceName: string, defaultHost: string, opts: GrpcClientOptions, projectId: string): GapicClientBase;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn initialize(_: auto, alloc: std.mem.Allocator): !void;
    fn close(_: auto);
    fn isReady(): bool;
    fn getUniverseDomain(): string;
    fn getProjectId(): string;
}

export enum ComputeOpStatus {
    Pending = 0,
    Running = 1,
    Done = 2
}

export fn parseComputeOpStatus(raw: string): ComputeOpStatus;
export fn computeOpStatusStr(s: ComputeOpStatus): string;
export enum ComputeOpScope {
    Global = 0,
    Regional = 1,
    Zonal = 2
}

export class ComputeOperation {
    id: string,
    name: string,
    scope: ComputeOpScope,
    project: string,
    regionOrZone: string,
    operationType: string,
    targetLink: string,
    status: ComputeOpStatus,
    progress: u8,
    httpErrorStatusCode: u16,
    httpErrorMessage: string,
    warningCount: u32,
    fn isDone(): bool;
    fn hasError(): bool;
    fn buildPollUrl(alloc: std.mem.Allocator): ![]u8;
}

export class ComputeOperationsClient {
    ops: std.ArrayListUnmanaged(ComputeOperation),
    fn init(): ComputeOperationsClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn upsert(_: auto, alloc: std.mem.Allocator, op: ComputeOperation): !void;
    fn get(project: string, name: string): ComputeOperation?;
    fn waitSummary(project: string, name: string): Status;
    fn countDone(): usize;
}

export enum GrpcCompression {
    Identity = 0,
    Gzip = 1,
    Deflate = 2
}

export fn compressionName(c: GrpcCompression): string;
export fn parseCompression(raw: string): GrpcCompression?;
export fn negotiateCompression(acceptEncodingHeader: string, preferred: GrpcCompression): GrpcCompression;
export class CompressionPolicy {
    algorithm: GrpcCompression,
    minPayloadBytes: usize,
    fn shouldCompress(payloadLen: usize): bool;
}

export class CompressionStats {
    framesCompressed: u64,
    framesUncompressed: u64,
    rawBytesTotal: u64,
    wireBytesTotal: u64,
    fn init(): CompressionStats;
    fn record(_: auto, rawBytes: usize, wireBytes: usize, compressed: bool);
    fn compressionRatio(): f64;
    fn bytesSaved(): u64;
}

export class RetryThrottleBucket {
    maxTokens: f64,
    tokenRatio: f64,
    tokens: f64,
    throttledCount: u64,
    fn init(maxTokens: f64, tokenRatio: f64): RetryThrottleBucket;
    fn recordSuccess(_: auto);
    fn recordFailure(_: auto);
    fn allowRetry(_: auto): bool;
    fn isThrottled(): bool;
}

export class DeadlineBudget {
    absoluteDeadlineMs: u64,
    parentTimeoutMs: u64,
    fn fromTimeout(nowMs: u64, timeoutMs: u64): DeadlineBudget;
    fn remainingMs(nowMs: u64): u64;
    fn isExpired(nowMs: u64): bool;
    fn deriveChildTimeoutMs(nowMs: u64, requestedChildMs: u64): u64;
}

export class MethodMetrics {
    serviceName: string,
    methodName: string,
    totalCalls: u64,
    okCalls: u64,
    errorCalls: u64,
    totalRetries: u64,
    totalLatencyMs: u64,
    requestBytes: u64,
    responseBytes: u64,
    statusCounts: [17]u64,
    fn avgLatencyMs(): f64;
    fn errorRate(): f64;
    fn countForStatus(s: Status): u64;
}

export class ClientMetricsRegistry {
    entries: std.ArrayListUnmanaged(MethodMetrics),
    fn init(): ClientMetricsRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findOrCreate(_: auto, alloc: std.mem.Allocator, service: string, method: string): !usize;
    fn recordCall(_: auto, alloc: std.mem.Allocator, service: string, method: string, status: Status, latencyMs: u64, retries: u32, reqBytes: usize, respBytes: usize): !void;
    fn get(service: string, method: string): MethodMetrics?;
    fn totalCallsAcrossAll(): u64;
}

export class ServiceMethodRule {
    service: string,
    method: string,
    timeoutMs: u64,
    waitForReady: bool,
    maxRequestBytes: usize,
    maxResponseBytes: usize,
    maxAttempts: u32,
    initialBackoffMs: u64,
    maxBackoffMs: u64,
    backoffMultiplier: f64,
    retryUnavailable: bool,
    retryDeadlineExceeded: bool,
}

export class ServiceConfigResolver {
    rules: std.ArrayListUnmanaged(ServiceMethodRule),
    loadBalancingPolicy: string,
    retryThrottlingMaxTokens: f64,
    retryThrottlingTokenRatio: f64,
    fn init(): ServiceConfigResolver;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: ServiceMethodRule): !void;
    fn addDurationRule(_: auto, alloc: std.mem.Allocator, service: string, method: string, timeoutStr: string, maxAttempts: u32, retryUnavailable: bool): !void;
    fn resolve(service: string, method: string): ServiceMethodRule?;
    fn isStatusRetryableFor(service: string, method: string, code: Status): bool;
}

export enum InterceptorPhase {
    BeforeSend = 0,
    AfterReceive = 1,
    OnError = 2
}

export enum InterceptorAction {
    Continue = 0,
    ShortCircuitOk = 1,
    AbortWithStatus = 2
}

export enum InterceptorKind {
    InjectHeader = 0,
    RequireHeader = 1,
    ClampTimeout = 2,
    BlockMethod = 3
}

export class InterceptorRule {
    name: string,
    kind: InterceptorKind,
    key: string,
    value: string,
    maxTimeoutMs: u64,
    abortStatus: Status,
    enabled: bool,
}

export class InterceptedCallContext {
    serviceName: string,
    methodName: string,
    timeoutMs: u64,
    metadata: MetadataMap,
    aborted: bool,
    abortStatus: Status,
    abortReason: string,
    rulesExecuted: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InterceptorChain {
    rules: std.ArrayListUnmanaged(InterceptorRule),
    fn init(): InterceptorChain;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addHeaderInjection(_: auto, alloc: std.mem.Allocator, name: string, key: string, value: string): !void;
    fn addRequiredHeader(_: auto, alloc: std.mem.Allocator, name: string, key: string): !void;
    fn addTimeoutClamp(_: auto, alloc: std.mem.Allocator, name: string, maxMs: u64): !void;
    fn addMethodBlock(_: auto, alloc: std.mem.Allocator, name: string, methodName: string, status: Status): !void;
    fn runBeforeSend(alloc: std.mem.Allocator, ctx: &mut InterceptedCallContext): !InterceptorAction;
    fn count(): usize;
}

export class LibraryTelemetryInfo {
    langName: string,
    langVersion: string,
    gapicName: string,
    gapicVersion: string,
    gaxVersion: string,
    transportName: string,
    transportVersion: string,
    gcclVersion: string,
    fn formatHeader(alloc: std.mem.Allocator): ![]u8;
}

export class QuotaWindow {
    quotaName: string,
    limitPerWindow: u64,
    windowDurationMs: u64,
    windowStartMs: u64,
    usedInWindow: u64,
    totalBlocked: u64,
    fn tryConsume(_: auto, units: u64, nowMs: u64): bool;
    fn remaining(): u64;
}

export class ApiQuotaTracker {
    windows: std.ArrayListUnmanaged(QuotaWindow),
    fn init(): ApiQuotaTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerQuota(_: auto, alloc: std.mem.Allocator, name: string, limit: u64, windowMs: u64): !void;
    fn consume(_: auto, name: string, units: u64, nowMs: u64): bool;
    fn remainingFor(name: string): u64?;
}

export enum EmulatorKind {
    PubSub = 0,
    Firestore = 1,
    Spanner = 2,
    Bigtable = 3,
    Datastore = 4,
    Storage = 5
}

export fn emulatorEnvVarName(kind: EmulatorKind): string;
export class ResolvedTarget {
    host: string,
    port: u16,
    useTls: bool,
    isEmulator: bool,
    fn formatAuthority(alloc: std.mem.Allocator): ![]u8;
}

export fn parseEndpointHostPort(raw: string, defaultPort: u16, isEmulator: bool): ResolvedTarget;
export fn resolveEmulatorOrProd(emulatorEnvValue: string, prodHost: string, prodPort: u16): ResolvedTarget;
export fn etagsMatch(aIn: string, bIn: string, weakComparison: bool): bool;
export fn normalizeEtagToken(raw: string): string;
export class CachedEtagEntry {
    url: string,
    etag: string,
    body: string,
    storedAtMs: u64,
    ttlMs: u64,
    hits: u64,
    fn isFresh(nowMs: u64): bool;
}

export class EtagResponseCache {
    entries: std.ArrayListUnmanaged(CachedEtagEntry),
    maxEntries: usize,
    totalHits: u64,
    totalMisses: u64,
    totalNotModified: u64,
    fn init(maxEntries: usize): EtagResponseCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn put(_: auto, alloc: std.mem.Allocator, url: string, etag: string, body: string, nowMs: u64, ttlMs: u64): !void;
    fn getFresh(_: auto, url: string, nowMs: u64): string?;
    fn getEtagFor(url: string): string?;
    fn onNotModified(_: auto, url: string, nowMs: u64): string?;
    fn invalidate(_: auto, url: string): bool;
    fn size(): usize;
}

export class EndpointProbeResult {
    endpoint: string,
    port: u16,
    reachable: bool,
    latencyMs: u64,
    status: Status,
}

export class ClientDiagnosticSnapshot {
    serviceName: string,
    endpoint: string,
    transport: TransportMode,
    universeDomain: string,
    circuitState: CircuitState,
    readySubchannels: usize,
    totalCalls: u64,
    totalFailures: u64,
    meanLatencyMs: f64,
    p95LatencyMs: u64,
    activeWarnings: usize,
    fn isHealthy(): bool;
    fn errorRatePercent(): f64;
    fn formatReport(alloc: std.mem.Allocator): ![]u8;
}

export fn selectFastestEndpoint(probes: &[]EndpointProbeResult): EndpointProbeResult?;
export fn countProbesByStatus(probes: &[]EndpointProbeResult, status: Status): usize;
export fn formatProbeLine(alloc: std.mem.Allocator, p: EndpointProbeResult): ![]u8;
export fn isValidUniverseDomain(raw: string): bool;
export class UniverseConfig {
    universeDomain: string,
    servicePrefix: string,
    region: string,
    useMtls: bool,
    useRep: bool,
    fn buildHost(alloc: std.mem.Allocator): ![]u8;
}

export fn isPrivateServiceConnectHost(host: string): bool;
export fn isRegionalRepHost(host: string): bool;
export fn buildRegionalEndpoint(alloc: std.mem.Allocator, region: string, service: string, universeDomain: string): ![]u8;
export fn extractUniverseFromHost(host: string): string;
export fn universeDomainsEqual(a: string, b: string): bool;
export fn buildUniverseTokenUri(alloc: std.mem.Allocator, universeDomain: string): ![]u8;
export fn buildUniverseStsUri(alloc: std.mem.Allocator, universeDomain: string): ![]u8;
export fn buildUniverseIamCredsHost(alloc: std.mem.Allocator, universeDomain: string): ![]u8;
export fn isVpcScRestrictedHost(host: string): bool;
export fn isDefaultPublicUniverse(universeDomain: string): bool;
