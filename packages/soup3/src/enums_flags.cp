// packages/soup3/src/enums_flags.cp — libsoup3 Enumerations, Bitflags, HTTP Status Codes & Constants

const std = @import("std");

pub const SOUP_MAJOR_VERSION: u32 = 3;
pub const SOUP_MINOR_VERSION: u32 = 6;
pub const SOUP_MICRO_VERSION: u32 = 0;

pub const COOKIE_MAX_AGE_ONE_HOUR: i32 = 3600;
pub const COOKIE_MAX_AGE_ONE_DAY: i32 = 86400;
pub const COOKIE_MAX_AGE_ONE_WEEK: i32 = 604800;
pub const COOKIE_MAX_AGE_ONE_YEAR: i32 = 31536000;
pub const FORM_MIME_TYPE_MULTIPART: []const u8 = "multipart/form-data";
pub const FORM_MIME_TYPE_URLENCODED: []const u8 = "application/x-www-form-urlencoded";
pub const HSTS_POLICY_MAX_AGE_PAST: u64 = 0;
pub const HTTP_URI_FLAGS: u32 = 0x0000018E;

pub fn checkVersion(major: u32, minor: u32, micro: u32): bool {
    if (SOUP_MAJOR_VERSION > major) { return true; }
    if (SOUP_MAJOR_VERSION < major) { return false; }
    if (SOUP_MINOR_VERSION > minor) { return true; }
    if (SOUP_MINOR_VERSION < minor) { return false; }
    return SOUP_MICRO_VERSION >= micro;
}

pub enum CacheType: u32 {
    SingleUser = 0,
    Shared = 1,
}

pub enum CookieJarAcceptPolicy: u32 {
    Always = 0,
    Never = 1,
    NoThirdParty = 2,
    GrandfatheredThirdParty = 3,
}

pub enum DateFormat: u32 {
    Http = 1,
    Cookie = 2,
}

pub enum Encoding: u32 {
    Unrecognized = 0,
    None = 1,
    ContentLength = 2,
    Eof = 3,
    Chunked = 4,
    Byteranges = 5,
}

pub enum HTTPVersion: u32 {
    Http10 = 0,
    Http11 = 1,
    Http20 = 2,
}

pub fn httpVersionStr(v: HTTPVersion): []const u8 {
    switch (v) {
        HTTPVersion.Http10 => return "HTTP/1.0",
        HTTPVersion.Http11 => return "HTTP/1.1",
        HTTPVersion.Http20 => return "HTTP/2.0",
    }
}

pub fn parseHttpVersion(s: []const u8): (HTTPVersion)? {
    if (std.mem.eql(u8, s, "HTTP/1.0")) { return HTTPVersion.Http10; }
    if (std.mem.eql(u8, s, "HTTP/1.1")) { return HTTPVersion.Http11; }
    if (std.mem.eql(u8, s, "HTTP/2.0") || std.mem.eql(u8, s, "HTTP/2")) { return HTTPVersion.Http20; }
    return null;
}

pub enum LoggerLogLevel: u32 {
    None = 0,
    Minimal = 1,
    Headers = 2,
    Body = 3,
}

pub enum MemoryUse: u32 {
    Static = 0,
    Take = 1,
    Copy = 2,
}

pub enum MessageHeadersType: u32 {
    Request = 0,
    Response = 1,
    Multipart = 2,
}

pub enum MessagePriority: u32 {
    VeryLow = 0,
    Low = 1,
    Normal = 2,
    High = 3,
    VeryHigh = 4,
}

pub enum SameSitePolicy: u32 {
    None = 0,
    Lax = 1,
    Strict = 2,
}

pub fn sameSitePolicyStr(p: SameSitePolicy): []const u8 {
    switch (p) {
        SameSitePolicy.None => return "None",
        SameSitePolicy.Lax => return "Lax",
        SameSitePolicy.Strict => return "Strict",
    }
}

pub fn parseSameSitePolicy(s: []const u8): SameSitePolicy {
    if (std.ascii.eqlIgnoreCase(s, "strict")) { return SameSitePolicy.Strict; }
    if (std.ascii.eqlIgnoreCase(s, "lax")) { return SameSitePolicy.Lax; }
    return SameSitePolicy.None;
}

pub enum SessionError: u32 {
    Parsing = 0,
    Encoding = 1,
    TooManyRedirects = 2,
    TooManyRestarts = 3,
    RedirectNoLocation = 4,
    RedirectBadUri = 5,
    MessageAlreadyInQueue = 6,
}

pub enum TLDError: u32 {
    InvalidHostname = 0,
    IsIpAddress = 1,
    NotEnoughDomains = 2,
    NoBaseDomain = 3,
    NoPslData = 4,
}

pub enum URIComponent: u32 {
    None = 0,
    Scheme = 1,
    User = 2,
    Password = 3,
    AuthParams = 4,
    Host = 5,
    Port = 6,
    Path = 7,
    Query = 8,
    Fragment = 9,
}

pub enum WebsocketCloseCode: u16 {
    Normal = 1000,
    GoingAway = 1001,
    ProtocolError = 1002,
    UnsupportedData = 1003,
    NoStatus = 1005,
    Abnormal = 1006,
    BadData = 1007,
    PolicyViolation = 1008,
    TooBig = 1009,
    NoExtension = 1010,
    ServerError = 1011,
    TlsHandshake = 1015,
}

pub enum WebsocketConnectionType: u32 {
    Unknown = 0,
    Client = 1,
    Server = 2,
}

pub enum WebsocketDataType: u32 {
    Text = 1,
    Binary = 2,
}

pub enum WebsocketError: u32 {
    Failed = 0,
    NotWebsocket = 1,
    BadHandshake = 2,
    BadOrigin = 3,
}

pub enum WebsocketState: u32 {
    Open = 1,
    Closing = 2,
    Closed = 3,
}

pub enum Status: u32 {
    None = 0,
    Continue = 100,
    SwitchingProtocols = 101,
    Processing = 102,
    Ok = 200,
    Created = 201,
    Accepted = 202,
    NonAuthoritative = 203,
    NoContent = 204,
    ResetContent = 205,
    PartialContent = 206,
    MultiStatus = 207,
    MultipleChoices = 300,
    MovedPermanently = 301,
    Found = 302,
    SeeOther = 303,
    NotModified = 304,
    UseProxy = 305,
    NotAppearingInThisProtocol = 306,
    TemporaryRedirect = 307,
    PermanentRedirect = 308,
    BadRequest = 400,
    Unauthorized = 401,
    PaymentRequired = 402,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    NotAcceptable = 406,
    ProxyUnauthorized = 407,
    RequestTimeout = 408,
    Conflict = 409,
    Gone = 410,
    LengthRequired = 411,
    PreconditionFailed = 412,
    RequestEntityTooLarge = 413,
    RequestUriTooLong = 414,
    UnsupportedMediaType = 415,
    InvalidRange = 416,
    ExpectationFailed = 417,
    MisdirectedRequest = 421,
    UnprocessableEntity = 422,
    Locked = 423,
    FailedDependency = 424,
    TooManyRequests = 429,
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateway = 502,
    ServiceUnavailable = 503,
    GatewayTimeout = 504,
    HttpVersionNotSupported = 505,
    InsufficientStorage = 507,
    NotExtended = 510,
}

pub fn statusFromCode(code: u32): Status {
    switch (code) {
        0 => return Status.None,
        100 => return Status.Continue,
        101 => return Status.SwitchingProtocols,
        102 => return Status.Processing,
        200 => return Status.Ok,
        201 => return Status.Created,
        202 => return Status.Accepted,
        203 => return Status.NonAuthoritative,
        204 => return Status.NoContent,
        205 => return Status.ResetContent,
        206 => return Status.PartialContent,
        207 => return Status.MultiStatus,
        300 => return Status.MultipleChoices,
        301 => return Status.MovedPermanently,
        302 => return Status.Found,
        303 => return Status.SeeOther,
        304 => return Status.NotModified,
        305 => return Status.UseProxy,
        306 => return Status.NotAppearingInThisProtocol,
        307 => return Status.TemporaryRedirect,
        308 => return Status.PermanentRedirect,
        400 => return Status.BadRequest,
        401 => return Status.Unauthorized,
        402 => return Status.PaymentRequired,
        403 => return Status.Forbidden,
        404 => return Status.NotFound,
        405 => return Status.MethodNotAllowed,
        406 => return Status.NotAcceptable,
        407 => return Status.ProxyUnauthorized,
        408 => return Status.RequestTimeout,
        409 => return Status.Conflict,
        410 => return Status.Gone,
        411 => return Status.LengthRequired,
        412 => return Status.PreconditionFailed,
        413 => return Status.RequestEntityTooLarge,
        414 => return Status.RequestUriTooLong,
        415 => return Status.UnsupportedMediaType,
        416 => return Status.InvalidRange,
        417 => return Status.ExpectationFailed,
        421 => return Status.MisdirectedRequest,
        422 => return Status.UnprocessableEntity,
        423 => return Status.Locked,
        424 => return Status.FailedDependency,
        429 => return Status.TooManyRequests,
        500 => return Status.InternalServerError,
        501 => return Status.NotImplemented,
        502 => return Status.BadGateway,
        503 => return Status.ServiceUnavailable,
        504 => return Status.GatewayTimeout,
        505 => return Status.HttpVersionNotSupported,
        507 => return Status.InsufficientStorage,
        510 => return Status.NotExtended,
        else => return Status.None,
    }
}

pub fn statusGetPhrase(code: u32): []const u8 {
    switch (code) {
        100 => return "Continue",
        101 => return "Switching Protocols",
        102 => return "Processing",
        200 => return "OK",
        201 => return "Created",
        202 => return "Accepted",
        203 => return "Non-Authoritative Information",
        204 => return "No Content",
        205 => return "Reset Content",
        206 => return "Partial Content",
        207 => return "Multi-Status",
        300 => return "Multiple Choices",
        301 => return "Moved Permanently",
        302 => return "Found",
        303 => return "See Other",
        304 => return "Not Modified",
        305 => return "Use Proxy",
        307 => return "Temporary Redirect",
        308 => return "Permanent Redirect",
        400 => return "Bad Request",
        401 => return "Unauthorized",
        402 => return "Payment Required",
        403 => return "Forbidden",
        404 => return "Not Found",
        405 => return "Method Not Allowed",
        406 => return "Not Acceptable",
        407 => return "Proxy Authentication Required",
        408 => return "Request Timeout",
        409 => return "Conflict",
        410 => return "Gone",
        411 => return "Length Required",
        412 => return "Precondition Failed",
        413 => return "Request Entity Too Large",
        414 => return "Request-URI Too Long",
        415 => return "Unsupported Media Type",
        416 => return "Requested Range Not Satisfiable",
        417 => return "Expectation Failed",
        421 => return "Misdirected Request",
        422 => return "Unprocessable Entity",
        423 => return "Locked",
        424 => return "Failed Dependency",
        429 => return "Too Many Requests",
        500 => return "Internal Server Error",
        501 => return "Not Implemented",
        502 => return "Bad Gateway",
        503 => return "Service Unavailable",
        504 => return "Gateway Timeout",
        505 => return "HTTP Version Not Supported",
        507 => return "Insufficient Storage",
        510 => return "Not Extended",
        else => return "Unknown",
    }
}

pub fn statusIsInformational(code: u32): bool { return code >= 100 && code < 200; }
pub fn statusIsSuccessful(code: u32): bool { return code >= 200 && code < 300; }
pub fn statusIsRedirection(code: u32): bool { return code >= 300 && code < 400; }
pub fn statusIsClientError(code: u32): bool { return code >= 400 && code < 500; }
pub fn statusIsServerError(code: u32): bool { return code >= 500 && code < 600; }

// Bitflags (auto/flags.rs)
pub struct Cacheability {
    pub bits: u32;

    pub const CACHEABLE: u32 = 1;
    pub const UNCACHEABLE: u32 = 2;
    pub const INVALIDATES: u32 = 4;
    pub const VALIDATES: u32 = 8;

    pub static fn empty(): Cacheability { return Cacheability { bits: 0 }; }
    pub static fn fromBits(b: u32): Cacheability { return Cacheability { bits: b }; }
    pub fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
    pub fn withFlag(flag: u32): Cacheability { return Cacheability { bits: _.bits | flag }; }
    pub fn withoutFlag(flag: u32): Cacheability { return Cacheability { bits: _.bits & (~flag) }; }
}

pub struct Expectation {
    pub bits: u32;

    pub const UNRECOGNIZED: u32 = 1;
    pub const CONTINUE: u32 = 2;

    pub static fn empty(): Expectation { return Expectation { bits: 0 }; }
    pub static fn fromBits(b: u32): Expectation { return Expectation { bits: b }; }
    pub fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
    pub fn withFlag(flag: u32): Expectation { return Expectation { bits: _.bits | flag }; }
}

pub struct MessageFlags {
    pub bits: u32;

    pub const NO_REDIRECT: u32 = 2;
    pub const NEW_CONNECTION: u32 = 4;
    pub const IDEMPOTENT: u32 = 8;
    pub const DO_NOT_USE_AUTH_CACHE: u32 = 16;
    pub const COLLECT_METRICS: u32 = 32;

    pub static fn empty(): MessageFlags { return MessageFlags { bits: 0 }; }
    pub static fn fromBits(b: u32): MessageFlags { return MessageFlags { bits: b }; }
    pub fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
    pub fn withFlag(flag: u32): MessageFlags { return MessageFlags { bits: _.bits | flag }; }
    pub fn withoutFlag(flag: u32): MessageFlags { return MessageFlags { bits: _.bits & (~flag) }; }
}

pub struct ServerListenOptions {
    pub bits: u32;

    pub const HTTPS: u32 = 1;
    pub const IPV4_ONLY: u32 = 2;
    pub const IPV6_ONLY: u32 = 4;

    pub static fn empty(): ServerListenOptions { return ServerListenOptions { bits: 0 }; }
    pub static fn fromBits(b: u32): ServerListenOptions { return ServerListenOptions { bits: b }; }
    pub fn contains(flag: u32): bool { return (_.bits & flag) == flag; }
    pub fn withFlag(flag: u32): ServerListenOptions { return ServerListenOptions { bits: _.bits | flag }; }
}

pub const SoupErr = error{
    InvalidUri,
    InvalidHeader,
    InvalidCookie,
    InvalidForm,
    InvalidDate,
    InvalidAuth,
    InvalidMultipart,
    InvalidWebsocketFrame,
    InvalidHandshake,
    PayloadTooLarge,
    NotFound,
    Unauthorized,
    CapacityExceeded,
    TldInvalidHostname,
    TldIsIpAddress,
    TldNotEnoughDomains,
    TldNoBaseDomain,
    OutOfMemory,
};
