// Type definitions for CP

export enum Scheme {
    Http,
    Https
}

export enum DsnError {
    None,
    InvalidScheme,
    InvalidUrl,
    NoHost,
    NoProjectId,
    NoPublicKey,
    InvalidPort
}

export class Auth {
    public_key: &[]u8,
    secret_key: (&[]u8)?,
    client_agent: (&[]u8)?,
    timestamp: i64?,
    version: u16,
    fn toHeaderString(alloc: std.mem.Allocator): ![]u8;
}

export class DsnParseResult {
    ok: bool,
    dsn: Dsn,
    err: DsnError,
}

export class Dsn {
    alloc: std.mem.Allocator,
    scheme: Scheme,
    public_key: []u8,
    secret_key: ([]u8)?,
    host: []u8,
    port: u16,
    path: []u8,
    project_id: []u8,
    fn empty(alloc: std.mem.Allocator): Dsn;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Dsn;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): DsnParseResult;
    fn toAuth(client_agent: (&[]u8)?): Auth;
    fn envelopeApiUrl(alloc: std.mem.Allocator): ![]u8;
    fn storeApiUrl(alloc: std.mem.Allocator): ![]u8;
    fn buildEndpointUrl(alloc: std.mem.Allocator, endpoint: &[]u8): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export enum Level {
    Debug,
    Info,
    Warning,
    Error,
    Fatal
}

export enum SessionStatus {
    Ok,
    Exited,
    Crashed,
    Abnormal
}

export enum SessionMode {
    Application,
    Request
}

export class KeyValue {
    key: &[]u8,
    value: &[]u8,
}

export class User {
    id: (&[]u8)?,
    email: (&[]u8)?,
    ip_address: (&[]u8)?,
    username: (&[]u8)?,
    segment: (&[]u8)?,
    fn empty(): User;
}

export class Breadcrumb {
    timestamp: i64,
    ty: &[]u8,
    category: (&[]u8)?,
    level: Level,
    message: (&[]u8)?,
    fn defaultBreadcrumb(msg: &[]u8): Breadcrumb;
}

export class Frame {
    function: (&[]u8)?,
    filename: (&[]u8)?,
    abs_path: (&[]u8)?,
    module: (&[]u8)?,
    lineno: u64?,
    colno: u64?,
    in_app: bool?,
    package_name: (&[]u8)?,
    fn new(function_name: &[]u8, filename: &[]u8, lineno: u64): Frame;
}

export class Stacktrace {
    alloc: std.mem.Allocator,
    frames: std.ArrayList(Frame),
    fn init(alloc: std.mem.Allocator): Stacktrace;
    fn deinit(_: auto);
    fn addFrame(_: auto, frame: Frame): !void;
}

export class ExceptionValue {
    ty: &[]u8,
    value: (&[]u8)?,
    module: (&[]u8)?,
    mechanism_type: &[]u8,
    handled: bool,
    frames: (&[]Frame)?,
    fn new(ty: &[]u8, value: &[]u8): ExceptionValue;
}

export fn newEventId(): [32]u8;
export fn newSpanId(): [16]u8;
export fn appendJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class SentryEvent {
    alloc: std.mem.Allocator,
    event_id: [32]u8,
    level: Level,
    timestamp: i64,
    message: (&[]u8)?,
    logger: (&[]u8)?,
    platform: &[]u8,
    release: (&[]u8)?,
    dist: (&[]u8)?,
    environment: (&[]u8)?,
    server_name: (&[]u8)?,
    transaction: (&[]u8)?,
    user: User?,
    tags: std.ArrayList(KeyValue),
    extra: std.ArrayList(KeyValue),
    breadcrumbs: std.ArrayList(Breadcrumb),
    exceptions: std.ArrayList(ExceptionValue),
    fingerprint: std.ArrayList([]const u8),
    fn new(alloc: std.mem.Allocator): SentryEvent;
    fn fromMessage(alloc: std.mem.Allocator, msg: &[]u8, level: Level): SentryEvent;
    fn deinit(_: auto);
    fn addTag(_: auto, key: &[]u8, value: &[]u8): !void;
    fn addExtra(_: auto, key: &[]u8, value: &[]u8): !void;
    fn addBreadcrumb(_: auto, crumb: Breadcrumb): !void;
    fn addException(_: auto, exc: ExceptionValue): !void;
    fn eventIdStr(): &[]u8;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SessionUpdate {
    sid: [32]u8,
    distinct_id: (&[]u8)?,
    init_flag: bool,
    started: i64,
    timestamp: i64,
    status: SessionStatus,
    errors: u64,
    duration: f64?,
    release: (&[]u8)?,
    environment: (&[]u8)?,
    fn start(release: (&[]u8)?, environment: (&[]u8)?): SessionUpdate;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class Span {
    span_id: [16]u8,
    trace_id: [32]u8,
    parent_span_id: [16]u8?,
    op: (&[]u8)?,
    description: (&[]u8)?,
    status: (&[]u8)?,
    start_timestamp: i64,
    timestamp: i64?,
    fn new(trace_id: [32]u8, op: &[]u8, description: &[]u8): Span;
}

export class Transaction {
    alloc: std.mem.Allocator,
    event_id: [32]u8,
    name: &[]u8,
    trace_id: [32]u8,
    span_id: [16]u8,
    start_timestamp: i64,
    timestamp: i64,
    spans: std.ArrayList(Span),
    release: (&[]u8)?,
    environment: (&[]u8)?,
    fn new(alloc: std.mem.Allocator, name: &[]u8): Transaction;
    fn deinit(_: auto);
    fn addSpan(_: auto, span: Span): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class Attachment {
    filename: &[]u8,
    content_type: &[]u8,
    buffer: &[]u8,
}

export class LogEntry {
    timestamp: i64,
    level: Level,
    body: &[]u8,
    trace_id: [32]u8?,
}

export class MetricEntry {
    name: &[]u8,
    unit: &[]u8,
    value: f64,
    metric_type: &[]u8,
}

export enum EnvelopeItemKind {
    Event,
    Session,
    Transaction,
    Attachment,
    Logs,
    Metrics,
    ClientReport
}

export class EnvelopeItem {
    kind: EnvelopeItemKind,
    payload: []u8,
    filename: (&[]u8)?,
    content_type: (&[]u8)?,
    item_count: usize,
    fn clone(alloc: std.mem.Allocator): !EnvelopeItem;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvelopeHeader {
    event_id: [32]u8?,
    dsn: (&[]u8)?,
    sent_at: i64?,
    sdk_name: &[]u8,
    sdk_version: &[]u8,
    fn defaultHeader(): EnvelopeHeader;
}

export class Envelope {
    alloc: std.mem.Allocator,
    header: EnvelopeHeader,
    items: std.ArrayList(EnvelopeItem),
    fn new(alloc: std.mem.Allocator): Envelope;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Envelope;
    fn itemCount(): usize;
    fn isEmpty(): bool;
    fn addItem(_: auto, item: EnvelopeItem): !void;
    fn addEvent(_: auto, event: &SentryEvent): !void;
    fn addSession(_: auto, session: &SessionUpdate): !void;
    fn addTransaction(_: auto, tx: &Transaction): !void;
    fn addAttachment(_: auto, att: Attachment): !void;
    fn addRawItem(_: auto, kind: EnvelopeItemKind, payload: &[]u8, count: usize): !void;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
}

export enum ClientReportReason {
    QueueOverflow,
    CacheOverflow,
    RatelimitBackoff,
    NetworkError,
    SampleRate,
    BeforeSend,
    EventProcessor,
    SendError,
    InternalError
}

export enum RateLimitingCategory {
    Any,
    Error,
    Session,
    Transaction,
    Attachment,
    LogItem,
    TraceMetric
}

export class DiscardedEvent {
    reason: ClientReportReason,
    category: RateLimitingCategory,
    quantity: u64,
}

export class ClientReportRecorder {
    alloc: std.mem.Allocator,
    outcomes: std.ArrayList(DiscardedEvent),
    fn new(alloc: std.mem.Allocator): ClientReportRecorder;
    fn deinit(_: auto);
    fn recordLost(_: auto, reason: ClientReportReason, category: RateLimitingCategory, quantity: u64);
    fn recordLostItem(_: auto, item: &EnvelopeItem, reason: ClientReportReason);
    fn recordLostEnvelope(_: auto, envelope: &Envelope, reason: ClientReportReason);
    fn totalDiscarded(): u64;
    fn discardedForReason(reason: ClientReportReason): u64;
    fn clear(_: auto);
}

export class RateLimitTimeout {
    until_ms: i64?,
    fn none(): RateLimitTimeout;
    fn update(_: auto, until_ms: i64);
    fn remainingMs(now_ms: i64): u64?;
}

export fn parseHttpDateMs(header: &[]u8): i64?;
export class RateLimiter {
    global: RateLimitTimeout,
    error_limit: RateLimitTimeout,
    session: RateLimitTimeout,
    transaction: RateLimitTimeout,
    attachment: RateLimitTimeout,
    log_item: RateLimitTimeout,
    trace_metric: RateLimitTimeout,
    fn new(): RateLimiter;
    fn updateFromRetryAfterAt(_: auto, header: &[]u8, now_ms: i64);
    fn updateFromRetryAfter(_: auto, header: &[]u8);
    fn updateFromSentryHeaderAt(_: auto, header: &[]u8, now_ms: i64);
    fn updateFromSentryHeader(_: auto, header: &[]u8);
    fn updateFrom429At(_: auto, now_ms: i64);
    fn updateFrom429(_: auto);
    fn updateFromHeaders(_: auto, sentry_rate_limits: (&[]u8)?, retry_after: (&[]u8)?, status_code: u16, now_ms: i64);
    fn isDisabledAt(category: RateLimitingCategory, now_ms: i64): u64?;
    fn isDisabled(category: RateLimitingCategory): u64?;
    fn isEnabledAt(category: RateLimitingCategory, now_ms: i64): bool;
    fn isEnabled(category: RateLimitingCategory): bool;
    fn nextUpdate(now_ms: i64): u64?;
    fn filterAt(alloc: std.mem.Allocator, envelope: &Envelope, recorder: (&mut ClientReportRecorder)?, now_ms: i64): !Envelope?;
    fn filterEnvelope(alloc: std.mem.Allocator, envelope: &Envelope): !Envelope?;
}

export enum TransportKind {
    Reqwest,
    Curl,
    Ureq,
    EmbeddedSvc,
    Memory,
    Noop
}

export enum TlsProvider {
    NativeTls,
    Rustls,
    GlobalCaStore
}

export class HttpTransportConfig {
    dsn: Dsn,
    user_agent: &[]u8,
    http_proxy: (&[]u8)?,
    https_proxy: (&[]u8)?,
    accept_invalid_certs: bool,
    channel_capacity: usize,
    gzip_enabled: bool,
    tls_provider: TlsProvider,
    timeout_ms: u64,
    fn fromDsn(dsn: Dsn): HttpTransportConfig;
    fn deinit(_: auto);
    fn resolveProxy(): (&[]u8)?;
    fn buildAuthHeader(alloc: std.mem.Allocator): ![]u8;
    fn envelopeUrl(alloc: std.mem.Allocator): ![]u8;
}

export class HttpResponse {
    status: u16,
    retry_after: (&[]u8)?,
    sentry_rate_limits: (&[]u8)?,
    body: &[]u8,
    fn ok(): HttpResponse;
    fn statusOnly(code: u16): HttpResponse;
}

export enum TransportSendResult {
    Ok,
    RateLimited,
    PayloadTooLarge,
    SendError,
    NetworkError,
    QueueOverflow,
    InternalError
}

export class TransportThreadOptions {
    channel_capacity: usize,
    fn new(): TransportThreadOptions;
    fn withChannelCapacity(capacity: usize): TransportThreadOptions;
}

export class SentRequest {
    url: []u8,
    auth_header: []u8,
    payload: []u8,
    compressed: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BackgroundTransportQueue {
    alloc: std.mem.Allocator,
    capacity: usize,
    shutdown_flag: bool,
    queue: std.ArrayList(Envelope),
    rate_limiter: RateLimiter,
    recorder: ClientReportRecorder,
    sent_requests: std.ArrayList(SentRequest),
    target_url: []u8,
    auth_header: []u8,
    gzip_enabled: bool,
    simulated_response: HttpResponse?,
    simulate_network_error: bool,
    flush_count: u64,
    fn init(alloc: std.mem.Allocator, target_url: &[]u8, auth_header: &[]u8, capacity: usize, gzip_enabled: bool): !BackgroundTransportQueue;
    fn deinit(_: auto);
    fn enqueue(_: auto, envelope: &Envelope): TransportSendResult;
    fn processHttpResponse(_: auto, envelope: &Envelope, resp: HttpResponse, now_ms: i64): TransportSendResult;
    fn drainAt(_: auto, now_ms: i64): usize;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
    fn pendingCount(): usize;
    fn sentCount(): usize;
}

export class ReqwestHttpTransportOptions {
    general_options: HttpTransportConfig,
    custom_client_name: (&[]u8)?,
    fn fromOptions(opts: HttpTransportConfig): ReqwestHttpTransportOptions;
    fn withClientName(name: &[]u8): ReqwestHttpTransportOptions;
    fn build(alloc: std.mem.Allocator): !ReqwestHttpTransport;
}

export class ReqwestHttpTransport {
    queue: BackgroundTransportQueue,
    accept_invalid_certs: bool,
    resolved_proxy: (&[]u8)?,
    fn withOptions(alloc: std.mem.Allocator, opts: ReqwestHttpTransportOptions): !ReqwestHttpTransport;
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
}

export class CurlHttpTransportOptions {
    general_options: HttpTransportConfig,
    verbose: bool,
    fn fromOptions(opts: HttpTransportConfig): CurlHttpTransportOptions;
    fn withVerbose(verbose: bool): CurlHttpTransportOptions;
    fn build(alloc: std.mem.Allocator): !CurlHttpTransport;
}

export class CurlHttpTransport {
    queue: BackgroundTransportQueue,
    verbose: bool,
    accept_invalid_certs: bool,
    resolved_proxy: (&[]u8)?,
    fn withOptions(alloc: std.mem.Allocator, opts: CurlHttpTransportOptions): !CurlHttpTransport;
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
}

export class UreqHttpTransportOptions {
    general_options: HttpTransportConfig,
    tls_provider: TlsProvider,
    fn fromOptions(opts: HttpTransportConfig): UreqHttpTransportOptions;
    fn withTlsProvider(provider: TlsProvider): UreqHttpTransportOptions;
    fn build(alloc: std.mem.Allocator): !UreqHttpTransport;
}

export class UreqHttpTransport {
    queue: BackgroundTransportQueue,
    tls_provider: TlsProvider,
    accept_invalid_certs: bool,
    resolved_proxy: (&[]u8)?,
    fn withOptions(alloc: std.mem.Allocator, opts: UreqHttpTransportOptions): !UreqHttpTransport;
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
}

export class EmbeddedSVCHttpTransportOptions {
    general_options: HttpTransportConfig,
    use_global_ca_store: bool,
    fn fromOptions(opts: HttpTransportConfig): EmbeddedSVCHttpTransportOptions;
    fn build(alloc: std.mem.Allocator): !EmbeddedSVCHttpTransport;
}

export class EmbeddedSVCHttpTransport {
    queue: BackgroundTransportQueue,
    use_global_ca_store: bool,
    fn withOptions(alloc: std.mem.Allocator, opts: EmbeddedSVCHttpTransportOptions): !EmbeddedSVCHttpTransport;
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
}

export class MemoryTransport {
    queue: BackgroundTransportQueue,
    fn new(alloc: std.mem.Allocator, capacity: usize): !MemoryTransport;
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
    fn sentCount(): usize;
}

export class TransportHandle {
    kind: TransportKind,
    queue: BackgroundTransportQueue,
    accept_invalid_certs: bool,
    tls_provider: TlsProvider,
    resolved_proxy: (&[]u8)?,
    fn deinit(_: auto);
    fn sendEnvelope(_: auto, envelope: &Envelope): TransportSendResult;
    fn flush(_: auto, timeout_ms: u64): bool;
    fn shutdown(_: auto, timeout_ms: u64): bool;
}

export class DefaultTransportFactory {
    kind: TransportKind,
    fn defaultFactory(): DefaultTransportFactory;
    fn forKind(kind: TransportKind): DefaultTransportFactory;
    fn createTransportWithOptions(alloc: std.mem.Allocator, opts: &HttpTransportConfig): !TransportHandle;
}

export enum IntegrationKind {
    AttachStacktrace,
    DebugImages,
    Context,
    Panic,
    ProcessStacktrace,
    Custom
}

export class Integration {
    name: &[]u8,
    kind: IntegrationKind,
    enabled: bool,
    fn builtin(kind: IntegrationKind): Integration;
    fn custom(name: &[]u8): Integration;
}

export class ClientOptions {
    alloc: std.mem.Allocator,
    dsn: (&[]u8)?,
    release: (&[]u8)?,
    environment: (&[]u8)?,
    dist: (&[]u8)?,
    server_name: (&[]u8)?,
    user_agent: &[]u8,
    sample_rate: f32,
    traces_sample_rate: f32,
    max_breadcrumbs: usize,
    attach_stacktrace: bool,
    send_default_pii: bool,
    debug: bool,
    default_integrations: bool,
    auto_session_tracking: bool,
    session_mode: SessionMode,
    shutdown_timeout_ms: u64,
    http_proxy: (&[]u8)?,
    https_proxy: (&[]u8)?,
    accept_invalid_certs: bool,
    transport_kind: TransportKind,
    transport_channel_capacity: usize,
    tls_provider: TlsProvider,
    gzip_enabled: bool,
    integrations: std.ArrayList(Integration),
    owned_strings: std.ArrayList([]u8),
    fn new(alloc: std.mem.Allocator): ClientOptions;
    fn deinit(_: auto);
    fn withDsn(_: auto, dsn: &[]u8): &mut ClientOptions;
    fn withRelease(_: auto, rel: &[]u8): &mut ClientOptions;
    fn withEnvironment(_: auto, env: &[]u8): &mut ClientOptions;
    fn withSampleRate(_: auto, rate: f32): &mut ClientOptions;
    fn withTracesSampleRate(_: auto, rate: f32): &mut ClientOptions;
    fn withDefaultIntegrations(_: auto, enabled: bool): &mut ClientOptions;
    fn withAutoSessionTracking(_: auto, enabled: bool): &mut ClientOptions;
    fn withSessionMode(_: auto, mode: SessionMode): &mut ClientOptions;
    fn withShutdownTimeoutMs(_: auto, ms: u64): &mut ClientOptions;
    fn withTransportKind(_: auto, kind: TransportKind): &mut ClientOptions;
    fn withChannelCapacity(_: auto, cap: usize): &mut ClientOptions;
    fn addIntegration(_: auto, integration: Integration): !void;
}

export fn applyDefaults(opts: &mut ClientOptions): !void;
export class Scope {
    alloc: std.mem.Allocator,
    level: Level?,
    transaction: (&[]u8)?,
    user: User?,
    tags: std.ArrayList(KeyValue),
    extra: std.ArrayList(KeyValue),
    breadcrumbs: std.ArrayList(Breadcrumb),
    max_breadcrumbs: usize,
    active_session: SessionUpdate?,
    fn new(alloc: std.mem.Allocator): Scope;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Scope;
    fn setTag(_: auto, key: &[]u8, value: &[]u8): !void;
    fn removeTag(_: auto, key: &[]u8);
    fn setExtra(_: auto, key: &[]u8, value: &[]u8): !void;
    fn setUser(_: auto, user: User?);
    fn setLevel(_: auto, level: Level?);
    fn setTransaction(_: auto, tx: (&[]u8)?);
    fn addBreadcrumb(_: auto, crumb: Breadcrumb): !void;
    fn clearBreadcrumbs(_: auto);
    fn clear(_: auto);
    fn applyToEvent(event: &mut SentryEvent): !void;
}

export class Client {
    alloc: std.mem.Allocator,
    dsn: Dsn?,
    release: (&[]u8)?,
    environment: (&[]u8)?,
    dist: (&[]u8)?,
    server_name: (&[]u8)?,
    sample_rate: f32,
    shutdown_timeout_ms: u64,
    transport: TransportHandle?,
    closed: bool,
    integration_count: usize,
    fn fromOptions(alloc: std.mem.Allocator, opts: &ClientOptions): !Client;
    fn deinit(_: auto);
    fn isEnabled(): bool;
    fn captureEvent(_: auto, event: &mut SentryEvent): ![32]u8;
    fn captureMessage(_: auto, msg: &[]u8, level: Level): ![32]u8;
    fn captureTransaction(_: auto, tx: &Transaction): ![32]u8;
    fn sendEnvelope(_: auto, envelope: &Envelope);
    fn flush(_: auto, timeout_ms: u64?): bool;
    fn close(_: auto, timeout_ms: u64?): bool;
}

export class Hub {
    alloc: std.mem.Allocator,
    client: Client?,
    scopes: std.ArrayList(Scope),
    last_event_id: [32]u8?,
    fn new(alloc: std.mem.Allocator): !Hub;
    fn deinit(_: auto);
    fn bindClient(_: auto, client: Client?);
    fn currentScope(_: auto): &mut Scope;
    fn pushScope(_: auto): !void;
    fn popScope(_: auto): bool;
    fn addBreadcrumb(_: auto, crumb: Breadcrumb): !void;
    fn startSession(_: auto);
    fn endSession(_: auto);
    fn captureEvent(_: auto, event: &mut SentryEvent): ![32]u8;
    fn captureMessage(_: auto, msg: &[]u8, level: Level): ![32]u8;
    fn captureException(_: auto, ty: &[]u8, value: &[]u8): ![32]u8;
}

export class ClientInitGuard {
    hub: Hub,
    auto_session_tracking: bool,
    session_mode: SessionMode,
    disposed: bool,
    fn isEnabled(): bool;
    fn close(_: auto): bool;
    fn deinit(_: auto);
}

export fn init(alloc: std.mem.Allocator, opts: &mut ClientOptions): !ClientInitGuard;
export fn initFromDsn(alloc: std.mem.Allocator, dsn_str: &[]u8): !ClientInitGuard;
