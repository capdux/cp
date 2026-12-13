// Type definitions for CP

export fn checkVersion(major: u32, minor: u32, micro: u32): bool;
export enum CacheType {
    SingleUser = 0,
    Shared = 1
}

export enum CookieJarAcceptPolicy {
    Always = 0,
    Never = 1,
    NoThirdParty = 2,
    GrandfatheredThirdParty = 3
}

export enum DateFormat {
    Http = 1,
    Cookie = 2
}

export enum Encoding {
    Unrecognized = 0,
    None = 1,
    ContentLength = 2,
    Eof = 3,
    Chunked = 4,
    Byteranges = 5
}

export enum HTTPVersion {
    Http10 = 0,
    Http11 = 1,
    Http20 = 2
}

export fn httpVersionStr(v: HTTPVersion): &[]u8;
export fn parseHttpVersion(s: &[]u8): HTTPVersion?;
export enum LoggerLogLevel {
    None = 0,
    Minimal = 1,
    Headers = 2,
    Body = 3
}

export enum MemoryUse {
    Static = 0,
    Take = 1,
    Copy = 2
}

export enum MessageHeadersType {
    Request = 0,
    Response = 1,
    Multipart = 2
}

export enum MessagePriority {
    VeryLow = 0,
    Low = 1,
    Normal = 2,
    High = 3,
    VeryHigh = 4
}

export enum SameSitePolicy {
    None = 0,
    Lax = 1,
    Strict = 2
}

export fn sameSitePolicyStr(p: SameSitePolicy): &[]u8;
export fn parseSameSitePolicy(s: &[]u8): SameSitePolicy;
export enum SessionError {
    Parsing = 0,
    Encoding = 1,
    TooManyRedirects = 2,
    TooManyRestarts = 3,
    RedirectNoLocation = 4,
    RedirectBadUri = 5,
    MessageAlreadyInQueue = 6
}

export enum TLDError {
    InvalidHostname = 0,
    IsIpAddress = 1,
    NotEnoughDomains = 2,
    NoBaseDomain = 3,
    NoPslData = 4
}

export enum URIComponent {
    None = 0,
    Scheme = 1,
    User = 2,
    Password = 3,
    AuthParams = 4,
    Host = 5,
    Port = 6,
    Path = 7,
    Query = 8,
    Fragment = 9
}

export enum WebsocketCloseCode {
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
    TlsHandshake = 1015
}

export enum WebsocketConnectionType {
    Unknown = 0,
    Client = 1,
    Server = 2
}

export enum WebsocketDataType {
    Text = 1,
    Binary = 2
}

export enum WebsocketError {
    Failed = 0,
    NotWebsocket = 1,
    BadHandshake = 2,
    BadOrigin = 3
}

export enum WebsocketState {
    Open = 1,
    Closing = 2,
    Closed = 3
}

export enum Status {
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
    NotExtended = 510
}

export fn statusFromCode(code: u32): Status;
export fn statusGetPhrase(code: u32): &[]u8;
export fn statusIsInformational(code: u32): bool;
export fn statusIsSuccessful(code: u32): bool;
export fn statusIsRedirection(code: u32): bool;
export fn statusIsClientError(code: u32): bool;
export fn statusIsServerError(code: u32): bool;
export class Cacheability {
    bits: u32,
    fn empty(): Cacheability;
    fn fromBits(b: u32): Cacheability;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): Cacheability;
    fn withoutFlag(flag: u32): Cacheability;
}

export class Expectation {
    bits: u32,
    fn empty(): Expectation;
    fn fromBits(b: u32): Expectation;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): Expectation;
}

export class MessageFlags {
    bits: u32,
    fn empty(): MessageFlags;
    fn fromBits(b: u32): MessageFlags;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): MessageFlags;
    fn withoutFlag(flag: u32): MessageFlags;
}

export class ServerListenOptions {
    bits: u32,
    fn empty(): ServerListenOptions;
    fn fromBits(b: u32): ServerListenOptions;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): ServerListenOptions;
}

export class Uri {
    scheme: &[]u8,
    user: &[]u8,
    password: &[]u8,
    host: &[]u8,
    port: u16,
    path: &[]u8,
    query: &[]u8,
    fragment: &[]u8,
    fn empty(): Uri;
    fn parse(input: &[]u8): !Uri;
    fn effectivePort(): u16;
    fn isHttps(): bool;
    fn isDefaultPort(): bool;
    fn equal(other: Uri): bool;
    fn withScheme(new_scheme: &[]u8): Uri;
    fn withPath(new_path: &[]u8): Uri;
    fn format(buf: []u8): &[]u8;
    fn requestTarget(buf: []u8): &[]u8;
}

export fn defaultPortForScheme(scheme: &[]u8): u16;
export fn uriEqual(a: Uri, b: Uri): bool;
export fn appendSlice(buf: []u8, pos: usize, s: &[]u8): usize;
export fn isUnreservedUriChar(c: u8): bool;
export fn hexDigit(n: u8): u8;
export fn hexVal(c: u8): u8?;
export fn formEncodeComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn formDecodeComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class FormEntry {
    key: &[]u8,
    value: &[]u8,
}

export class FormData {
    entries: [MAX_FORM_ENTRIES]FormEntry,
    len: usize,
    fn init(): FormData;
    fn add(_: auto, key: &[]u8, value: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn encode(allocator: std.mem.Allocator): ![]u8;
}

export fn formDecode(allocator: std.mem.Allocator, encoded: &[]u8): !FormData;
export fn headerContains(header: &[]u8, token: &[]u8): bool;
export class QualityItem {
    value: &[]u8,
    q: f64,
}

export fn headerParseQualityList(header: &[]u8, out_buf: []QualityItem): usize;
export class ParsedRequestLine {
    method: &[]u8,
    path: &[]u8,
    version: HTTPVersion,
}

export fn headersParseRequestLine(line_in: &[]u8): !ParsedRequestLine;
export class ParsedStatusLine {
    version: HTTPVersion,
    status_code: u32,
    reason_phrase: &[]u8,
}

export fn headersParseStatusLine(line_in: &[]u8): !ParsedStatusLine;
export class HttpDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    weekday: u8,
    fn init(year: i32, month: u8, day: u8, hour: u8, minute: u8, second: u8): HttpDateTime;
    fn toUnixSeconds(): i64;
    fn fromUnixSeconds(ts: i64): HttpDateTime;
    fn format(fmt: DateFormat, buf: []u8): &[]u8;
}

export fn computeWeekday(year: i32, month: u8, day: u8): u8;
export fn weekdayName(wd: u8): &[]u8;
export fn monthName(m: u8): &[]u8;
export fn isIpAddressHost(host: &[]u8): bool;
export fn isKnownMultiLabelPublicSuffix(suffix: &[]u8): bool;
export fn tldDomainIsPublicSuffix(domain_in: &[]u8): bool;
export fn tldGetBaseDomain(hostname_in: &[]u8): !&[]u8;
export class HeaderEntry {
    name: &[]u8,
    value: &[]u8,
}

export class HeaderParam {
    key: &[]u8,
    value: &[]u8,
}

export class ByteRange {
    start: i64,
    end: i64,
    fn init(start: i64, end: i64): ByteRange;
    fn length(): i64;
}

export class ContentRangeInfo {
    start: i64,
    end: i64,
    total_length: i64,
}

export class ContentTypeInfo {
    mime_type: &[]u8,
    charset: &[]u8,
    boundary: &[]u8,
}

export class ContentDispositionInfo {
    disposition: &[]u8,
    name: &[]u8,
    filename: &[]u8,
}

export class MessageHeaders {
    headers_type: MessageHeadersType,
    entries: [MAX_HEADERS]HeaderEntry,
    len: usize,
    encoding_override: Encoding,
    content_length_override: i64?,
    fn init(htype: MessageHeadersType): MessageHeaders;
    fn headersType(): MessageHeadersType;
    fn count(): usize;
    fn clear(_: auto);
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn remove(_: auto, name: &[]u8);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getOne(name: &[]u8): (&[]u8)?;
    fn getFirst(name: &[]u8): (&[]u8)?;
    fn getList(name: &[]u8, buf: []u8): (&[]u8)?;
    fn contains(name: &[]u8): bool;
    fn headerContainsToken(name: &[]u8, token: &[]u8): bool;
    fn getEncoding(): Encoding;
    fn setEncoding(_: auto, enc: Encoding);
    fn getContentLength(): i64;
    fn setContentLength(_: auto, len_val: i64);
    fn getExpectations(): Expectation;
    fn setExpectations(_: auto, exp: Expectation): !void;
    fn getContentType(): ContentTypeInfo;
    fn setContentType(_: auto, content_type: &[]u8): !void;
    fn getContentDisposition(): ContentDispositionInfo;
    fn setContentDisposition(_: auto, disp: &[]u8): !void;
    fn getRanges(total_length: i64, out_buf: []ByteRange): usize;
    fn getContentRange(): ContentRangeInfo?;
    fn parseHeaderBlock(_: auto, block: &[]u8): !void;
    fn serialize(buf: []u8): &[]u8;
}

export class MessageBody {
    data: []u8,
    len: usize,
    cap: usize,
    allocator: std.mem.Allocator,
    accumulate: bool,
    completed: bool,
    fn init(allocator: std.mem.Allocator): MessageBody;
    fn deinit(_: auto);
    fn setAccumulate(_: auto, acc: bool);
    fn getAccumulate(): bool;
    fn truncate(_: auto);
    fn complete(_: auto);
    fn append(_: auto, chunk: &[]u8): !void;
    fn flatten(): &[]u8;
    fn getChunk(offset: usize, max_len: usize): &[]u8;
    fn length(): usize;
}

export class MessageMetrics {
    fetch_start: u64,
    dns_start: u64,
    dns_end: u64,
    connect_start: u64,
    connect_end: u64,
    tls_start: u64,
    request_start: u64,
    response_start: u64,
    response_end: u64,
    request_header_bytes_sent: u64,
    request_body_bytes_sent: u64,
    request_body_size: u64,
    response_header_bytes_received: u64,
    response_body_bytes_received: u64,
    response_body_size: u64,
    fn init(): MessageMetrics;
    fn totalDurationUs(): u64;
    fn dnsDurationUs(): u64;
    fn connectDurationUs(): u64;
    fn ttfbUs(): u64;
}

export class MultipartPart {
    headers: MessageHeaders,
    body: &[]u8,
    fn init(): MultipartPart;
}

export class Multipart {
    mime_type: &[]u8,
    boundary: &[]u8,
    parts: [MAX_MULTIPART_PARTS]MultipartPart,
    part_count: usize,
    fn init(mime_type: &[]u8, boundary: &[]u8): Multipart;
    fn getLength(): usize;
    fn appendPart(_: auto, hdrs: MessageHeaders, body: &[]u8): !void;
    fn appendFormString(_: auto, control_name: &[]u8, data: &[]u8, disp_buf: []u8): !void;
    fn appendFormFile(_: auto, control_name: &[]u8, filename: &[]u8, content_type: &[]u8, data: &[]u8, disp_buf: []u8): !void;
    fn getPart(idx: usize): MultipartPart?;
    fn serialize(allocator: std.mem.Allocator): ![]u8;
    fn parse(boundary: &[]u8, raw_body: &[]u8): !Multipart;
}

export class ContentSniffer {
    enabled: bool,
    fn init(): ContentSniffer;
    fn sniff(declared_type: &[]u8, payload: &[]u8): &[]u8;
}

export fn isMostlyText(data: &[]u8): bool;
export class ContentDecoder {
    accept_gzip: bool,
    accept_deflate: bool,
    accept_br: bool,
    fn init(): ContentDecoder;
    fn acceptEncodingHeader(): &[]u8;
    fn supportsEncoding(enc: &[]u8): bool;
}

export class Cookie {
    name: &[]u8,
    value: &[]u8,
    domain: &[]u8,
    path: &[]u8,
    expires_unix: i64?,
    secure: bool,
    http_only: bool,
    same_site: SameSitePolicy,
    fn init(name: &[]u8, value: &[]u8, domain: &[]u8, path: &[]u8, max_age: i32): Cookie;
    fn parse(header: &[]u8, origin: Uri?): !Cookie;
    fn setName(_: auto, n: &[]u8);
    fn setValue(_: auto, v: &[]u8);
    fn setDomain(_: auto, d: &[]u8);
    fn setPath(_: auto, p: &[]u8);
    fn setSecure(_: auto, s: bool);
    fn setHttpOnly(_: auto, h: bool);
    fn setSameSitePolicy(_: auto, p: SameSitePolicy);
    fn setExpires(_: auto, unix_ts: i64?);
    fn isExpired(now_unix: i64): bool;
    fn domainMatches(host: &[]u8): bool;
    fn pathMatches(req_path: &[]u8): bool;
    fn appliesToUri(uri: Uri): bool;
    fn equal(other: Cookie): bool;
    fn toCookieHeader(buf: []u8): &[]u8;
    fn toSetCookieHeader(buf: []u8): &[]u8;
}

export fn defaultCookiePath(uri_path: &[]u8): &[]u8;
export class CookieJar {
    cookies: [MAX_COOKIES]Cookie,
    len: usize,
    accept_policy: CookieJarAcceptPolicy,
    read_only: bool,
    persistent: bool,
    fn init(): CookieJar;
    fn initText(read_only: bool): CookieJar;
    fn isPersistent(): bool;
    fn getAcceptPolicy(): CookieJarAcceptPolicy;
    fn setAcceptPolicy(_: auto, policy: CookieJarAcceptPolicy);
    fn count(): usize;
    fn shouldAccept(uri: Uri, first_party: Uri?): bool;
    fn addCookie(_: auto, cookie: Cookie): !void;
    fn deleteCookie(_: auto, cookie: Cookie);
    fn setCookie(_: auto, uri: Uri, cookie_header: &[]u8): !void;
    fn setCookieWithFirstParty(_: auto, uri: Uri, first_party: Uri, cookie_header: &[]u8): !void;
    fn getCookies(uri: Uri, for_http: bool, buf: []u8): &[]u8;
    fn purgeExpired(_: auto, now_unix: i64);
    fn exportNetscapeText(buf: []u8): &[]u8;
}

export enum AuthScheme {
    Basic = 0,
    Digest = 1,
    Ntlm = 2,
    Negotiate = 3
}

export fn authSchemeName(scheme: AuthScheme): &[]u8;
export class Auth {
    scheme: AuthScheme,
    realm: &[]u8,
    host: &[]u8,
    username: &[]u8,
    password: &[]u8,
    nonce: &[]u8,
    opaque_val: &[]u8,
    qop: &[]u8,
    nonce_count: u32,
    is_proxy: bool,
    authenticated: bool,
    cancelled: bool,
    fn init(scheme: AuthScheme, host: &[]u8, realm: &[]u8, is_proxy: bool): Auth;
    fn basic(host: &[]u8, realm: &[]u8): Auth;
    fn digest(host: &[]u8, realm: &[]u8, nonce: &[]u8, qop: &[]u8): Auth;
    fn fromChallenge(host: &[]u8, header: &[]u8, is_proxy: bool): !Auth;
    fn authenticate(_: auto, username: &[]u8, password: &[]u8);
    fn cancel(_: auto);
    fn isAuthenticated(): bool;
    fn isCancelled(): bool;
    fn isForProxy(): bool;
    fn getSchemeName(): &[]u8;
    fn getRealm(): &[]u8;
    fn getHost(): &[]u8;
    fn getAuthorization(_: auto, method: &[]u8, path: &[]u8, buf: []u8): !&[]u8;
}

export fn extractQuotedParam(header: &[]u8, key: &[]u8): &[]u8;
export fn base64Encode(input: &[]u8, out_buf: []u8): &[]u8;
export fn base64Decode(input: &[]u8, out_buf: []u8): !&[]u8;
export fn md5Hex2(a: &[]u8, sep: &[]u8, b: &[]u8): [32]u8;
export fn md5Hex3(a: &[]u8, s1: &[]u8, b: &[]u8, s2: &[]u8, c: &[]u8): [32]u8;
export fn md5DigestResponseQop(ha1: &[]u8, nonce: &[]u8, nc: &[]u8, cnonce: &[]u8, qop: &[]u8, ha2: &[]u8): [32]u8;
export class AuthManagerEntry {
    uri_host: &[]u8,
    path_prefix: &[]u8,
    auth: Auth,
}

export class AuthManager {
    entries: [MAX_AUTH_ENTRIES]AuthManagerEntry,
    len: usize,
    fn init(): AuthManager;
    fn useAuth(_: auto, uri: Uri, auth: Auth): !void;
    fn lookupAuth(uri: Uri): Auth?;
    fn clearCachedCredentials(_: auto);
}

export class AuthDomain {
    realm: &[]u8,
    scheme: AuthScheme,
    paths: [MAX_DOMAIN_PATHS]&[]u8,
    path_count: usize,
    expected_user: &[]u8,
    expected_pass: &[]u8,
    fn basic(realm: &[]u8, expected_user: &[]u8, expected_pass: &[]u8): AuthDomain;
    fn digest(realm: &[]u8, expected_user: &[]u8, expected_pass: &[]u8): AuthDomain;
    fn addPath(_: auto, path: &[]u8): !void;
    fn covers(req_path: &[]u8): bool;
    fn checkBasicHeader(auth_header: &[]u8): bool;
    fn challengeHeader(buf: []u8): &[]u8;
}

export class HSTSPolicy {
    domain: &[]u8,
    max_age: u64,
    expires_unix: i64,
    include_subdomains: bool,
    is_session: bool,
    fn init(domain: &[]u8, max_age: u64, include_subdomains: bool, now_unix: i64): HSTSPolicy;
    fn initSessionPolicy(domain: &[]u8, include_subdomains: bool): HSTSPolicy;
    fn parseHeader(domain: &[]u8, sts_header: &[]u8, now_unix: i64): !HSTSPolicy;
    fn isExpired(now_unix: i64): bool;
    fn matchesHost(host: &[]u8): bool;
    fn equal(other: HSTSPolicy): bool;
}

export class HSTSEnforcer {
    policies: [MAX_HSTS_POLICIES]HSTSPolicy,
    len: usize,
    persistent: bool,
    fn init(): HSTSEnforcer;
    fn initDb(): HSTSEnforcer;
    fn isPersistent(): bool;
    fn count(): usize;
    fn setPolicy(_: auto, policy: HSTSPolicy): !void;
    fn hasValidPolicy(host: &[]u8, now_unix: i64): bool;
    fn upgradeUri(uri: Uri, now_unix: i64): Uri;
}

export class CacheEntry {
    uri_key: &[]u8,
    status_code: u32,
    etag: &[]u8,
    content_type: &[]u8,
    body: &[]u8,
    expires_unix: i64,
    last_used: u64,
    active: bool,
}

export class Cache {
    cache_type: CacheType,
    max_size: u64,
    current_size: u64,
    clock: u64,
    entries: [MAX_CACHE_ENTRIES]CacheEntry,
    fn init(cache_type: CacheType, max_size: u64): Cache;
    fn getMaxSize(): u64;
    fn setMaxSize(_: auto, sz: u64);
    fn clear(_: auto);
    fn store(_: auto, uri_key: &[]u8, status_code: u32, etag: &[]u8, content_type: &[]u8, body: &[]u8, expires_unix: i64): bool;
    fn lookup(_: auto, uri_key: &[]u8, now_unix: i64): CacheEntry?;
}

export class LogRecord {
    direction: u8,
    summary: &[]u8,
    body_bytes: usize,
}

export class Logger {
    level: LoggerLogLevel,
    max_body_size: i32,
    records: [MAX_LOG_RECORDS]LogRecord,
    count: usize,
    fn init(level: LoggerLogLevel, max_body_size: i32): Logger;
    fn setMaxBodySize(_: auto, sz: i32);
    fn getMaxBodySize(): i32;
    fn setLogLevel(_: auto, lvl: LoggerLogLevel);
    fn record(_: auto, direction: u8, summary: &[]u8, body_bytes: usize);
    fn totalLogged(): usize;
}

export class SoupMessage {
    method: &[]u8,
    uri: Uri,
    http_version: HTTPVersion,
    status_code: u32,
    reason_phrase: &[]u8,
    flags: MessageFlags,
    priority: MessagePriority,
    request_headers: MessageHeaders,
    response_headers: MessageHeaders,
    request_body: MessageBody,
    response_body: MessageBody,
    metrics: MessageMetrics,
    first_party: Uri?,
    site_for_cookies: Uri?,
    is_top_level_navigation: bool,
    tls_ciphersuite: &[]u8,
    fn init(allocator: std.mem.Allocator, method: &[]u8, uri_str: &[]u8): !SoupMessage;
    fn initFromUri(allocator: std.mem.Allocator, method: &[]u8, uri: Uri): SoupMessage;
    fn initFromEncodedForm(allocator: std.mem.Allocator, method: &[]u8, uri_str: &[]u8, form: FormData): !SoupMessage;
    fn initFromMultipart(allocator: std.mem.Allocator, uri_str: &[]u8, mp: Multipart, ct_buf: []u8): !SoupMessage;
    fn initOptionsPing(allocator: std.mem.Allocator, base_uri: Uri): SoupMessage;
    fn deinit(_: auto);
    fn getMethod(): &[]u8;
    fn setMethod(_: auto, m: &[]u8);
    fn getUri(): Uri;
    fn setUri(_: auto, u: Uri);
    fn getStatus(): Status;
    fn getStatusCode(): u32;
    fn getReasonPhrase(): &[]u8;
    fn setStatus(_: auto, code: u32, reason: (&[]u8)?);
    fn getHttpVersion(): HTTPVersion;
    fn setHttpVersion(_: auto, v: HTTPVersion);
    fn getPriority(): MessagePriority;
    fn setPriority(_: auto, p: MessagePriority);
    fn getFlags(): MessageFlags;
    fn setFlags(_: auto, f: MessageFlags);
    fn addFlags(_: auto, flag_bits: u32);
    fn removeFlags(_: auto, flag_bits: u32);
    fn queryFlags(flag_bits: u32): bool;
    fn setFirstParty(_: auto, u: Uri);
    fn setSiteForCookies(_: auto, u: Uri);
    fn setIsTopLevelNavigation(_: auto, top: bool);
    fn setRequestBodyBytes(_: auto, content_type: &[]u8, data: &[]u8): !void;
    fn isKeepalive(): bool;
    fn serializeHttp1Request(allocator: std.mem.Allocator): ![]u8;
    fn parseHttp1Response(_: auto, raw: &[]u8): !void;
}

export enum SessionFeatureKind {
    CookieJar = 0,
    AuthManager = 1,
    HstsEnforcer = 2,
    ContentSniffer = 3,
    ContentDecoder = 4,
    Cache = 5,
    Logger = 6
}

export class ServerMessage {
    method: &[]u8,
    uri: Uri,
    http_version: HTTPVersion,
    status_code: u32,
    reason_phrase: &[]u8,
    request_headers: MessageHeaders,
    response_headers: MessageHeaders,
    request_body: MessageBody,
    response_body: MessageBody,
    remote_host: &[]u8,
    paused: bool,
    fn init(allocator: std.mem.Allocator, method: &[]u8, uri: Uri): ServerMessage;
    fn deinit(_: auto);
    fn setStatus(_: auto, code: u32, reason: (&[]u8)?);
    fn setResponse(_: auto, content_type: &[]u8, body: &[]u8): !void;
    fn setRedirect(_: auto, status_code: u32, redirect_uri: &[]u8): !void;
    fn isOptionsPing(): bool;
    fn serializeHttp1Response(allocator: std.mem.Allocator): ![]u8;
}

export class StaticRoute {
    path_prefix: &[]u8,
    status_code: u32,
    content_type: &[]u8,
    body: &[]u8,
    active: bool,
}

export class Server {
    server_header: &[]u8,
    routes: [MAX_SERVER_ROUTES]StaticRoute,
    route_count: usize,
    auth_domains: [MAX_AUTH_DOMAINS]AuthDomain,
    auth_domain_count: usize,
    https_enabled: bool,
    raw_paths: bool,
    fn init(): Server;
    fn setServerHeader(_: auto, hdr: &[]u8);
    fn getServerHeader(): &[]u8;
    fn isHttps(): bool;
    fn setHttps(_: auto, enabled: bool);
    fn addStaticHandler(_: auto, path_prefix: &[]u8, status_code: u32, content_type: &[]u8, body: &[]u8): !void;
    fn removeHandler(_: auto, path_prefix: &[]u8);
    fn addAuthDomain(_: auto, domain: AuthDomain): !void;
    fn dispatch(_: auto, allocator: std.mem.Allocator, msg: &mut SoupMessage): !void;
}

export class Session {
    user_agent: &[]u8,
    accept_language: &[]u8,
    timeout_secs: u32,
    idle_timeout_secs: u32,
    max_conns: u32,
    max_conns_per_host: u32,
    cookie_jar: CookieJar,
    auth_manager: AuthManager,
    hsts_enforcer: HSTSEnforcer,
    sniffer: ContentSniffer,
    decoder: ContentDecoder,
    cache: Cache,
    logger: Logger,
    features_mask: u32,
    aborted: bool,
    fn init(): Session;
    fn setUserAgent(_: auto, ua: &[]u8);
    fn getUserAgent(): &[]u8;
    fn setAcceptLanguage(_: auto, lang: &[]u8);
    fn setTimeout(_: auto, secs: u32);
    fn getTimeout(): u32;
    fn setIdleTimeout(_: auto, secs: u32);
    fn getMaxConns(): u32;
    fn getMaxConnsPerHost(): u32;
    fn abort(_: auto);
    fn addFeature(_: auto, kind: SessionFeatureKind);
    fn removeFeature(_: auto, kind: SessionFeatureKind);
    fn hasFeature(kind: SessionFeatureKind): bool;
    fn sendLocal(_: auto, allocator: std.mem.Allocator, server: &mut Server, msg: &mut SoupMessage, now_unix: i64): !void;
}

export enum WebsocketOpcode {
    Continuation = 0,
    Text = 1,
    Binary = 2,
    Close = 8,
    Ping = 9,
    Pong = 10
}

export fn websocketOpcodeFromU4(v: u4): WebsocketOpcode?;
export fn computeWebsocketAccept(client_key: &[]u8, out_buf: []u8): &[]u8;
export fn buildClientHandshakeHeaders(hdrs: &mut MessageHeaders, host: &[]u8, ws_key: &[]u8, origin: &[]u8, protocol: &[]u8): !void;
export fn verifyServerHandshakeHeaders(hdrs: MessageHeaders, expected_key: &[]u8): bool;
export class WebsocketExtensionDeflate {
    enabled: bool,
    client_no_context_takeover: bool,
    server_no_context_takeover: bool,
    client_max_window_bits: u8,
    server_max_window_bits: u8,
    fn init(): WebsocketExtensionDeflate;
    fn configureFromHeader(_: auto, header: &[]u8): bool;
    fn requestHeader(buf: []u8): &[]u8;
}

export class WebsocketFrame {
    fin: bool,
    rsv1: bool,
    opcode: WebsocketOpcode,
    masked: bool,
    mask_key: [4]u8,
    payload: []u8,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn encode(allocator: std.mem.Allocator, fin: bool, opcode: WebsocketOpcode, payload: &[]u8, masked: bool, mask_key: [4]u8): ![]u8;
    fn decode(allocator: std.mem.Allocator, raw: &[]u8, max_payload: u64): !WebsocketFrame;
}

export class WebsocketConnection {
    uri: Uri,
    origin: &[]u8,
    protocol: &[]u8,
    conn_type: WebsocketConnectionType,
    state: WebsocketState,
    close_code: u16,
    close_reason: &[]u8,
    max_incoming_payload_size: u64,
    keepalive_interval: u32,
    deflate: WebsocketExtensionDeflate,
    frames_sent: u64,
    frames_received: u64,
    mask_counter: u32,
    fn init(uri: Uri, conn_type: WebsocketConnectionType, origin: &[]u8, protocol: &[]u8): WebsocketConnection;
    fn getState(): WebsocketState;
    fn getConnectionType(): WebsocketConnectionType;
    fn getCloseCode(): u16;
    fn getCloseData(): &[]u8;
    fn setMaxIncomingPayloadSize(_: auto, sz: u64);
    fn getMaxIncomingPayloadSize(): u64;
    fn setKeepaliveInterval(_: auto, secs: u32);
    fn getKeepaliveInterval(): u32;
    fn nextMaskKey(_: auto): [4]u8;
    fn encodeText(_: auto, allocator: std.mem.Allocator, text: &[]u8): ![]u8;
    fn encodeBinary(_: auto, allocator: std.mem.Allocator, data: &[]u8): ![]u8;
    fn encodePing(_: auto, allocator: std.mem.Allocator, data: &[]u8): ![]u8;
    fn encodeClose(_: auto, allocator: std.mem.Allocator, code: WebsocketCloseCode, reason: &[]u8): ![]u8;
    fn receiveFrame(_: auto, allocator: std.mem.Allocator, raw: &[]u8): !WebsocketFrame;
}

export class SessionBuilder {
    user_agent: &[]u8,
    accept_language: &[]u8,
    accept_language_auto: bool,
    timeout_secs: u32,
    idle_timeout_secs: u32,
    max_conns: u32,
    max_conns_per_host: u32,
    features_mask: u32,
    cookie_accept_policy: CookieJarAcceptPolicy,
    logger_level: LoggerLogLevel,
    logger_max_body: i32,
    cache_type: CacheType,
    cache_max_size: u64,
    fn init(): SessionBuilder;
    fn userAgent(_: auto, ua: &[]u8): &mut SessionBuilder;
    fn acceptLanguage(_: auto, lang: &[]u8): &mut SessionBuilder;
    fn acceptLanguageAuto(_: auto, enabled: bool): &mut SessionBuilder;
    fn timeout(_: auto, secs: u32): &mut SessionBuilder;
    fn idleTimeout(_: auto, secs: u32): &mut SessionBuilder;
    fn maxConns(_: auto, n: u32): &mut SessionBuilder;
    fn maxConnsPerHost(_: auto, n: u32): &mut SessionBuilder;
    fn enableFeature(_: auto, kind: SessionFeatureKind): &mut SessionBuilder;
    fn disableFeature(_: auto, kind: SessionFeatureKind): &mut SessionBuilder;
    fn cookieAcceptPolicy(_: auto, policy: CookieJarAcceptPolicy): &mut SessionBuilder;
    fn logger(_: auto, level: LoggerLogLevel, max_body: i32): &mut SessionBuilder;
    fn cache(_: auto, cache_type: CacheType, max_size: u64): &mut SessionBuilder;
    fn build(): Session;
}

export class ServerBuilder {
    server_header: &[]u8,
    https_enabled: bool,
    raw_paths: bool,
    fn init(): ServerBuilder;
    fn serverHeader(_: auto, hdr: &[]u8): &mut ServerBuilder;
    fn https(_: auto, enabled: bool): &mut ServerBuilder;
    fn rawPaths(_: auto, raw: bool): &mut ServerBuilder;
    fn build(): Server;
}

export class MessageBuilder {
    cfg_method: &[]u8,
    cfg_uri_str: &[]u8,
    cfg_http_version: HTTPVersion,
    cfg_priority: MessagePriority,
    cfg_flags: MessageFlags,
    cfg_content_type: &[]u8,
    cfg_body: &[]u8,
    cfg_is_top_level: bool,
    fn init(method: &[]u8, uri_str: &[]u8): MessageBuilder;
    fn httpVersion(_: auto, v: HTTPVersion): &mut MessageBuilder;
    fn priority(_: auto, p: MessagePriority): &mut MessageBuilder;
    fn flags(_: auto, f: MessageFlags): &mut MessageBuilder;
    fn bodyBytes(_: auto, content_type: &[]u8, data: &[]u8): &mut MessageBuilder;
    fn topLevelNavigation(_: auto, enabled: bool): &mut MessageBuilder;
    fn build(allocator: std.mem.Allocator): !SoupMessage;
}

export class CookieBuilder {
    cfg_name: &[]u8,
    cfg_value: &[]u8,
    cfg_domain: &[]u8,
    cfg_path: &[]u8,
    cfg_max_age: i32,
    cfg_secure: bool,
    cfg_http_only: bool,
    cfg_same_site: SameSitePolicy,
    fn init(name: &[]u8, value: &[]u8): CookieBuilder;
    fn domain(_: auto, d: &[]u8): &mut CookieBuilder;
    fn path(_: auto, p: &[]u8): &mut CookieBuilder;
    fn maxAge(_: auto, secs: i32): &mut CookieBuilder;
    fn secure(_: auto, s: bool): &mut CookieBuilder;
    fn httpOnly(_: auto, h: bool): &mut CookieBuilder;
    fn sameSite(_: auto, p: SameSitePolicy): &mut CookieBuilder;
    fn build(): Cookie;
}

export class CacheBuilder {
    cfg_cache_type: CacheType,
    cfg_max_size: u64,
    fn init(): CacheBuilder;
    fn cacheType(_: auto, ct: CacheType): &mut CacheBuilder;
    fn maxSize(_: auto, sz: u64): &mut CacheBuilder;
    fn build(): Cache;
}

export class LoggerBuilder {
    cfg_level: LoggerLogLevel,
    cfg_max_body_size: i32,
    fn init(): LoggerBuilder;
    fn level(_: auto, lvl: LoggerLogLevel): &mut LoggerBuilder;
    fn maxBodySize(_: auto, sz: i32): &mut LoggerBuilder;
    fn build(): Logger;
}

export class CookieJarBuilder {
    cfg_accept_policy: CookieJarAcceptPolicy,
    cfg_read_only: bool,
    cfg_persistent: bool,
    fn init(): CookieJarBuilder;
    fn acceptPolicy(_: auto, p: CookieJarAcceptPolicy): &mut CookieJarBuilder;
    fn readOnly(_: auto, ro: bool): &mut CookieJarBuilder;
    fn persistent(_: auto, p: bool): &mut CookieJarBuilder;
    fn build(): CookieJar;
}

export class HSTSEnforcerBuilder {
    cfg_persistent: bool,
    fn init(): HSTSEnforcerBuilder;
    fn persistent(_: auto, p: bool): &mut HSTSEnforcerBuilder;
    fn build(): HSTSEnforcer;
}

export class AuthDomainBuilder {
    cfg_realm: &[]u8,
    cfg_user: &[]u8,
    cfg_pass: &[]u8,
    cfg_use_digest: bool,
    fn init(realm: &[]u8): AuthDomainBuilder;
    fn credentials(_: auto, user: &[]u8, pass: &[]u8): &mut AuthDomainBuilder;
    fn digest(_: auto, enabled: bool): &mut AuthDomainBuilder;
    fn build(): AuthDomain;
}

export class WebsocketConnectionBuilder {
    cfg_uri: Uri,
    cfg_conn_type: WebsocketConnectionType,
    cfg_origin: &[]u8,
    cfg_protocol: &[]u8,
    cfg_max_payload: u64,
    cfg_keepalive: u32,
    fn init(uri: Uri, conn_type: WebsocketConnectionType): WebsocketConnectionBuilder;
    fn origin(_: auto, o: &[]u8): &mut WebsocketConnectionBuilder;
    fn protocol(_: auto, p: &[]u8): &mut WebsocketConnectionBuilder;
    fn maxIncomingPayloadSize(_: auto, sz: u64): &mut WebsocketConnectionBuilder;
    fn keepaliveInterval(_: auto, secs: u32): &mut WebsocketConnectionBuilder;
    fn build(): WebsocketConnection;
}

export fn encodeChunked(allocator: std.mem.Allocator, payload: &[]u8, chunk_size_in: usize): ![]u8;
export class ChunkedDecodeResult {
    body: []u8,
    trailers: MessageHeaders,
    bytes_consumed: usize,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn decodeChunked(allocator: std.mem.Allocator, raw: &[]u8): !ChunkedDecodeResult;
export enum ParserState {
    StartLine = 0,
    Headers = 1,
    Body = 2,
    Complete = 3,
    Failed = 4
}

export class ParsedHttp1Request {
    method: &[]u8,
    target: &[]u8,
    version: HTTPVersion,
    headers: MessageHeaders,
    body: &[]u8,
    is_chunked: bool,
    total_bytes: usize,
}

export fn parseHttp1Request(raw: &[]u8): !ParsedHttp1Request;
export class ParsedHttp1Response {
    version: HTTPVersion,
    status_code: u32,
    reason_phrase: &[]u8,
    headers: MessageHeaders,
    body: &[]u8,
    is_chunked: bool,
    total_bytes: usize,
}

export fn parseHttp1ResponseFull(raw: &[]u8): !ParsedHttp1Response;
export class KeepAliveState {
    version: HTTPVersion,
    requests_served: u32,
    max_requests: u32,
    timeout_secs: u32,
    closed: bool,
    fn init(version: HTTPVersion, max_requests: u32, timeout_secs: u32): KeepAliveState;
    fn shouldKeepAlive(req_hdrs: MessageHeaders, resp_hdrs: MessageHeaders): bool;
    fn onRequestCompleted(_: auto, req_hdrs: MessageHeaders, resp_hdrs: MessageHeaders): bool;
    fn formatKeepAliveHeader(buf: []u8): &[]u8;
}

export fn shouldSend100Continue(req_hdrs: MessageHeaders): bool;
export fn format100ContinueResponse(): &[]u8;
export fn isIdempotentMethod(method: &[]u8): bool;
export fn isSafeMethod(method: &[]u8): bool;
export fn statusAllowsBody(code: u32): bool;
export class CacheControl {
    no_cache: bool,
    no_store: bool,
    no_transform: bool,
    only_if_cached: bool,
    must_revalidate: bool,
    proxy_revalidate: bool,
    is_public: bool,
    is_private: bool,
    immutable: bool,
    max_age: u64?,
    s_maxage: u64?,
    max_stale: u64?,
    min_fresh: u64?,
    stale_while_revalidate: u64?,
    stale_if_error: u64?,
    fn empty(): CacheControl;
    fn parse(header: &[]u8): CacheControl;
    fn freshnessLifetime(is_shared_cache: bool): u64?;
    fn evaluateCacheability(is_shared_cache: bool, status_code: u32): Cacheability;
    fn format(buf: []u8): &[]u8;
}

export class EntityTag {
    weak: bool,
    tag: &[]u8,
    fn strong(tag: &[]u8): EntityTag;
    fn weakTag(tag: &[]u8): EntityTag;
    fn parse(raw_in: &[]u8): EntityTag?;
    fn strongEqual(other: EntityTag): bool;
    fn weakEqual(other: EntityTag): bool;
    fn format(buf: []u8): &[]u8;
}

export enum PreconditionOutcome {
    Proceed = 0,
    NotModified304 = 1,
    PreconditionFailed412 = 2
}

export fn etagListMatches(header: &[]u8, current: EntityTag, strong_cmp: bool): bool;
export fn evaluatePreconditions(method: &[]u8, req_hdrs: MessageHeaders, current_etag: EntityTag?, last_modified_unix: i64?, if_modified_since_unix: i64?, if_unmodified_since_unix: i64?): PreconditionOutcome;
export fn varyHeadersMatch(vary_header: &[]u8, stored_req: MessageHeaders, incoming_req: MessageHeaders): bool;
export enum ConnectionState {
    Idle = 0,
    InUse = 1,
    Closed = 2
}

export class ConnectionKey {
    host: &[]u8,
    port: u16,
    is_https: bool,
    fn fromUri(uri: Uri): ConnectionKey;
    fn equals(other: ConnectionKey): bool;
}

export class PooledConnection {
    id: u64,
    key: ConnectionKey,
    state: ConnectionState,
    version: HTTPVersion,
    created_at: i64,
    last_used_at: i64,
    requests_used: u32,
    active: bool,
    fn empty(): PooledConnection;
}

export class ConnectionPool {
    conns: [MAX_POOL_CONNS]PooledConnection,
    max_conns: u32,
    max_conns_per_host: u32,
    idle_timeout_secs: i64,
    next_id: u64,
    fn init(max_conns: u32, max_per_host: u32, idle_timeout_secs: i64): ConnectionPool;
    fn activeCount(): u32;
    fn hostCount(key: ConnectionKey): u32;
    fn evictIdle(_: auto, now_unix: i64): u32;
    fn acquire(_: auto, key: ConnectionKey, now_unix: i64): !u64;
    fn release(_: auto, conn_id: u64, reusable: bool, now_unix: i64): bool;
    fn closeAll(_: auto);
}

export class ProxyResolver {
    http_proxy: &[]u8,
    https_proxy: &[]u8,
    no_proxy: [MAX_NO_PROXY]&[]u8,
    no_proxy_count: usize,
    fn init(http_proxy: &[]u8, https_proxy: &[]u8): ProxyResolver;
    fn addNoProxy(_: auto, pattern: &[]u8): !void;
    fn isBypassed(host: &[]u8): bool;
    fn lookupProxy(uri: Uri): (&[]u8)?;
}

export class RedirectDecision {
    should_redirect: bool,
    next_method: &[]u8,
    next_uri: Uri,
    strip_auth: bool,
    strip_body: bool,
}

export class RedirectPolicy {
    max_redirects: u32,
    follow_redirects: bool,
    strip_auth_cross_origin: bool,
    fn defaultPolicy(): RedirectPolicy;
    fn evaluate(status_code: u32, method: &[]u8, current_uri: Uri, location_header: &[]u8, hops_so_far: u32): !RedirectDecision;
}

export class TlsPeerInfo {
    protocol_version: &[]u8,
    ciphersuite_name: &[]u8,
    subject_cn: &[]u8,
    issuer_cn: &[]u8,
    verified: bool,
    alpn_protocol: &[]u8,
    fn init(protocol_version: &[]u8, ciphersuite: &[]u8, subject_cn: &[]u8): TlsPeerInfo;
    fn isHttp2(): bool;
}

export class MediaType {
    type_part: &[]u8,
    subtype: &[]u8,
    charset: &[]u8,
    fn parse(raw: &[]u8): !MediaType;
    fn matches(pattern: MediaType): bool;
    fn specificity(): u8;
    fn isJson(): bool;
    fn isText(): bool;
}

export fn negotiateMediaType(accept_header: &[]u8, offered: &[]&[]u8): (&[]u8)?;
export class CorsPolicy {
    allow_origin: &[]u8,
    allow_methods: &[]u8,
    allow_headers: &[]u8,
    expose_headers: &[]u8,
    allow_credentials: bool,
    max_age: u32,
    fn permissive(): CorsPolicy;
    fn isOriginAllowed(origin: &[]u8): bool;
    fn isMethodAllowed(method: &[]u8): bool;
}

export class LinkEntry {
    uri_ref: &[]u8,
    rel: &[]u8,
    title: &[]u8,
}

export fn parseLinkHeader(header: &[]u8, out_buf: []LinkEntry): usize;
export class ForwardedEntry {
    for_addr: &[]u8,
    by_addr: &[]u8,
    host: &[]u8,
    proto: &[]u8,
    fn parse(header: &[]u8): ForwardedEntry;
}

export fn parseMonthAbbr(s: &[]u8): u8?;
export fn parseHttpDate(raw_in: &[]u8): !HttpDateTime;
export enum Http2FrameType {
    Data = 0,
    Headers = 1,
    Priority = 2,
    RstStream = 3,
    Settings = 4,
    PushPromise = 5,
    Ping = 6,
    GoAway = 7,
    WindowUpdate = 8,
    Continuation = 9
}

export fn http2FrameTypeFromU8(v: u8): Http2FrameType?;
export enum Http2ErrorCode {
    NoError = 0,
    ProtocolError = 1,
    InternalError = 2,
    FlowControlError = 3,
    SettingsTimeout = 4,
    StreamClosed = 5,
    FrameSizeError = 6,
    RefusedStream = 7,
    Cancel = 8,
    CompressionError = 9,
    ConnectError = 10,
    EnhanceYourCalm = 11,
    InadequateSecurity = 12,
    Http11Required = 13
}

export class Http2FrameHeader {
    length: u32,
    frame_type: Http2FrameType,
    flags: u8,
    stream_id: u32,
    fn init(length: u32, frame_type: Http2FrameType, flags: u8, stream_id: u32): Http2FrameHeader;
    fn encode(out: []u8): !void;
    fn decode(raw: &[]u8): !Http2FrameHeader;
    fn isEndStream(): bool;
    fn isEndHeaders(): bool;
    fn isAck(): bool;
}

export class Http2Settings {
    header_table_size: u32,
    enable_push: bool,
    max_concurrent_streams: u32,
    initial_window_size: u32,
    max_frame_size: u32,
    max_header_list_size: u32,
    fn defaultSettings(): Http2Settings;
    fn applyParam(_: auto, id: u16, val: u32): !void;
    fn encodePayload(out: []u8): !usize;
    fn decodePayload(_: auto, payload: &[]u8): !void;
}

export enum Http2StreamState {
    Idle = 0,
    Open = 1,
    HalfClosedLocal = 2,
    HalfClosedRemote = 3,
    Closed = 4
}

export class Http2FlowControl {
    send_window: i32,
    recv_window: i32,
    fn init(initial_window: i32): Http2FlowControl;
    fn consumeSend(_: auto, bytes: i32): bool;
    fn replenishSend(_: auto, increment: i32): !void;
    fn consumeRecv(_: auto, bytes: i32): bool;
}

export class HpackEntry {
    name: &[]u8,
    value: &[]u8,
}

export fn hpackStaticLookup(index: u8): HpackEntry?;
export fn hpackEncodeInt(val_in: u64, prefix_bits: u4, first_byte_mask: u8, out: []u8): !usize;
export class HpackIntDecoded {
    value: u64,
    bytes_read: usize,
}

export fn hpackDecodeInt(data: &[]u8, prefix_bits: u4): !HpackIntDecoded;
export fn pslIsSingleTld(label: &[]u8): bool;
export fn pslIsMultiLabelSuffix(suffix: &[]u8): bool;
export fn pslIsPublicSuffix(domain_in: &[]u8): bool;
export fn pslLabelCount(hostname_in: &[]u8): usize;
export fn pslGetBaseDomain(hostname_in: &[]u8): !&[]u8;
export fn pslIsSameSite(host_a: &[]u8, host_b: &[]u8): bool;
export fn mimeTypeForExtension(ext_in: &[]u8): &[]u8;
export fn mimeTypeForPath(path: &[]u8): &[]u8;
export fn extensionForMimeType(mime_in: &[]u8): (&[]u8)?;
export fn isCompressibleMimeType(mime_in: &[]u8): bool;
export fn isHopByHopHeader(name: &[]u8): bool;
export fn isCorsSafelistedRequestHeader(name: &[]u8): bool;
export fn isCorsSafelistedResponseHeader(name: &[]u8): bool;
export fn isForbiddenRequestHeader(name: &[]u8): bool;
export class HeaderMeta {
    canonical_name: &[]u8,
    direction: &[]u8,
    comma_joinable: bool,
}

export fn lookupStandardHeader(name: &[]u8): HeaderMeta?;
export class SseEvent {
    event_type: &[]u8,
    data: &[]u8,
    id: &[]u8,
    retry_ms: u64?,
    fn init(event_type: &[]u8, data: &[]u8): SseEvent;
    fn withId(event_type: &[]u8, data: &[]u8, id: &[]u8): SseEvent;
    fn serialize(buf: []u8): &[]u8;
}

export fn parseSseStream(raw: &[]u8, out_events: []SseEvent): usize;
export fn computeContentDigestSha256(payload: &[]u8, out_buf: []u8): &[]u8;
export fn verifyContentDigestSha256(payload: &[]u8, header_val: &[]u8): bool;
export fn formatBearerAuth(token: &[]u8, buf: []u8): &[]u8;
export fn extractBearerToken(auth_header: &[]u8): (&[]u8)?;
export fn negotiateWebsocketProtocol(client_header: &[]u8, supported: &[]&[]u8): (&[]u8)?;
export class BoundaryGenerator {
    seq: u64,
    fn init(seed: u64): BoundaryGenerator;
    fn next(_: auto, buf: []u8): &[]u8;
}

export class CspPolicy {
    default_src: &[]u8,
    script_src: &[]u8,
    style_src: &[]u8,
    img_src: &[]u8,
    connect_src: &[]u8,
    frame_ancestors: &[]u8,
    upgrade_insecure_requests: bool,
    fn parse(header: &[]u8): CspPolicy;
    fn allowsInlineScripts(): bool;
}

export class ServerTimingMetric {
    name: &[]u8,
    dur_ms: f64,
    desc: &[]u8,
}

export fn parseServerTiming(header: &[]u8, out_buf: []ServerTimingMetric): usize;
export fn parseRetryAfterSeconds(header_val: &[]u8): u64?;
export class RetryPolicy {
    max_retries: u32,
    base_delay_ms: u64,
    max_delay_ms: u64,
    retry_on_5xx: bool,
    retry_on_429: bool,
    retry_on_408: bool,
    fn defaultPolicy(): RetryPolicy;
    fn shouldRetry(attempt: u32, status_code: u32): bool;
    fn backoffDelayMs(attempt: u32): u64;
}

export class RateLimiter {
    capacity: f64,
    tokens: f64,
    refill_per_sec: f64,
    last_refill_ms: i64,
    fn init(capacity: f64, refill_per_sec: f64, now_ms: i64): RateLimiter;
    fn refill(_: auto, now_ms: i64);
    fn tryAcquire(_: auto, cost: f64, now_ms: i64): bool;
    fn availableTokens(): f64;
}

export enum CircuitState {
    Closed = 0,
    Open = 1,
    HalfOpen = 2
}

export class CircuitBreaker {
    state: CircuitState,
    failure_count: u32,
    success_count: u32,
    failure_threshold: u32,
    recovery_timeout_ms: i64,
    opened_at_ms: i64,
    fn init(failure_threshold: u32, recovery_timeout_ms: i64): CircuitBreaker;
    fn allowRequest(_: auto, now_ms: i64): bool;
    fn recordSuccess(_: auto);
    fn recordFailure(_: auto, now_ms: i64);
    fn getState(): CircuitState;
}

export class TraceParent {
    version: u8,
    trace_id: [32]u8,
    parent_id: [16]u8,
    trace_flags: u8,
    fn init(trace_id_hex: &[]u8, parent_id_hex: &[]u8, sampled: bool): !TraceParent;
    fn parse(header: &[]u8): !TraceParent;
    fn isSampled(): bool;
    fn format(buf: []u8): &[]u8;
}

export class RobotsRule {
    allow: bool,
    path_prefix: &[]u8,
}

export class RobotsTxt {
    rules: [MAX_ROBOTS_RULES]RobotsRule,
    rule_count: usize,
    crawl_delay_secs: u32?,
    sitemap: &[]u8,
    fn parse(content: &[]u8, user_agent: &[]u8): RobotsTxt;
    fn isAllowed(path: &[]u8): bool;
}

export class QueryParam {
    key: &[]u8,
    value: &[]u8,
}

export class QueryString {
    params: [MAX_QUERY_PARAMS]QueryParam,
    len: usize,
    fn parse(query: &[]u8): QueryString;
    fn get(key: &[]u8): (&[]u8)?;
    fn has(key: &[]u8): bool;
    fn count(): usize;
    fn format(buf: []u8): &[]u8;
}

export class UserAgentProduct {
    product: &[]u8,
    version: &[]u8,
}

export fn parseUserAgentFirstProduct(ua: &[]u8): UserAgentProduct;
export class HttpTrafficStats {
    total_requests: u64,
    success_2xx: u64,
    redirect_3xx: u64,
    client_err_4xx: u64,
    server_err_5xx: u64,
    bytes_sent: u64,
    bytes_received: u64,
    total_latency_us: u64,
    fn init(): HttpTrafficStats;
    fn record(_: auto, status_code: u32, sent: u64, recv: u64, latency_us: u64);
    fn avgLatencyUs(): u64;
    fn errorRate(): f64;
}

export class RouteParam {
    name: &[]u8,
    value: &[]u8,
}

export class RouteMatch {
    matched: bool,
    route_id: u32,
    params: [MAX_ROUTE_PARAMS]RouteParam,
    param_count: usize,
    fn none(): RouteMatch;
    fn getParam(name: &[]u8): (&[]u8)?;
}

export class DynamicRoute {
    method: &[]u8,
    pattern: &[]u8,
    route_id: u32,
    active: bool,
}

export fn matchPathPattern(pattern: &[]u8, path: &[]u8, out_match: &mut RouteMatch): bool;
export class PathRouter {
    routes: [MAX_DYNAMIC_ROUTES]DynamicRoute,
    count: usize,
    fn init(): PathRouter;
    fn add(_: auto, method: &[]u8, pattern: &[]u8, route_id: u32): !void;
    fn match(method: &[]u8, path: &[]u8): RouteMatch;
    fn allowedMethodsForPath(path: &[]u8, buf: []u8): &[]u8;
}

export class SecurityHeaders {
    hsts_max_age: u64,
    include_subdomains: bool,
    frame_options: &[]u8,
    content_type_nosniff: bool,
    referrer_policy: &[]u8,
    coop: &[]u8,
    corp: &[]u8,
    fn strictDefaults(): SecurityHeaders;
    fn apply(hdrs: &mut MessageHeaders, hsts_buf: []u8): !void;
}

export fn signCookieValue(value: &[]u8, secret: &[]u8, out_buf: []u8): !&[]u8;
export fn verifySignedCookieValue(signed: &[]u8, secret: &[]u8): (&[]u8)?;
export fn buildBasicAuthHeader(user: &[]u8, pass: &[]u8, out_buf: []u8): !&[]u8;
export fn isValidHttpToken(s: &[]u8): bool;
export fn isValidHeaderValue(s: &[]u8): bool;
export fn normalizeMethodUpper(method: &[]u8, buf: []u8): &[]u8;
export fn isRedirectStatus(code: u32): bool;
export fn isRetryableStatus(code: u32): bool;
export fn hasRequestBodyMethod(method: &[]u8): bool;
export fn defaultContentTypeForBody(is_json: bool): &[]u8;
