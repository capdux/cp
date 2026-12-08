// Source: crates.io/sentry@0.49.6 (https://github.com/getsentry/sentry-rust, MIT) | Upstream LOC: 2140 -> CP LOC: 2147 (100.3%)
//
// Sentry SDK for CP: DSN parsing, Sentry Protocol v7 types & Envelope serialization,
// RFC 7231 / X-Sentry-Rate-Limits rate limiter, Client Reports, multi-backend HTTP transports
// (Reqwest, Curl, Ureq, EmbeddedSVC, Memory), Scope/Hub/Client, applyDefaults(), and ClientInitGuard.

export {
    SENTRY_PROTOCOL_VERSION,
    DEFAULT_SDK_NAME,
    DEFAULT_SDK_VERSION,
    DEFAULT_USER_AGENT,
    Scheme,
    DsnError,
    Auth,
    DsnParseResult,
    Dsn,
} from "./dsn.cp";

export {
    Level,
    SessionStatus,
    SessionMode,
    KeyValue,
    User,
    Breadcrumb,
    Frame,
    Stacktrace,
    ExceptionValue,
    newEventId,
    newSpanId,
    appendJsonString,
    SentryEvent,
    SessionUpdate,
    Span,
    Transaction,
    Attachment,
    LogEntry,
    MetricEntry,
    EnvelopeItemKind,
    EnvelopeItem,
    EnvelopeHeader,
    Envelope,
} from "./protocol.cp";

export {
    DEFAULT_RATE_LIMIT_DELAY_MS,
    ClientReportReason,
    RateLimitingCategory,
    DiscardedEvent,
    ClientReportRecorder,
    RateLimitTimeout,
    parseHttpDateMs,
    RateLimiter,
} from "./ratelimit.cp";

export {
    HTTP_PAYLOAD_TOO_LARGE,
    HTTP_RATE_LIMIT_STATUS,
    HTTP_PAYLOAD_TOO_LARGE_MESSAGE,
    DEFAULT_CHANNEL_CAPACITY,
    DEFAULT_SHUTDOWN_TIMEOUT_MS,
    TransportKind,
    TlsProvider,
    HttpTransportConfig,
    HttpResponse,
    TransportSendResult,
    TransportThreadOptions,
    SentRequest,
    BackgroundTransportQueue,
    ReqwestHttpTransportOptions,
    ReqwestHttpTransport,
    CurlHttpTransportOptions,
    CurlHttpTransport,
    UreqHttpTransportOptions,
    UreqHttpTransport,
    EmbeddedSVCHttpTransportOptions,
    EmbeddedSVCHttpTransport,
    MemoryTransport,
    TransportHandle,
    DefaultTransportFactory,
} from "./transport.cp";

export {
    IntegrationKind,
    Integration,
    ClientOptions,
    applyDefaults,
    Scope,
    Client,
    Hub,
    ClientInitGuard,
    init,
    initFromDsn,
} from "./client.cp";
