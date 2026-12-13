// Type definitions for CP

export enum ErrorKind {
    None,
    InvalidHeaderName,
    InvalidHeaderValue,
    InvalidMethod,
    InvalidStatusCode,
    InvalidVersion,
    InvalidMime,
    InvalidDate,
    InvalidUrl,
    InvalidAuth,
    InvalidCacheControl,
    InvalidETag,
    InvalidForwarded,
    InvalidTraceContext,
    InvalidServerTiming,
    InvalidEncoding,
    InvalidQuality,
    MissingHeader,
    BufferOverflow,
    OutOfMemory,
    IoError,
    Custom
}

export class HttpError {
    status_code: StatusCode,
    kind: ErrorKind,
    msg: &[]u8,
    type_name: (&[]u8)?,
    owned_msg: ([]u8)?,
    allocator: std.mem.Allocator?,
    fn none(): HttpError;
    fn fromStr(status_code: StatusCode, msg: &[]u8): HttpError;
    fn init(status_code: StatusCode, kind: ErrorKind, msg: &[]u8): HttpError;
    fn internal(msg: &[]u8): HttpError;
    fn badRequest(kind: ErrorKind, msg: &[]u8): HttpError;
    fn oom(): HttpError;
    fn fromOwnedStr(allocator: std.mem.Allocator, status_code: StatusCode, kind: ErrorKind, msg: &[]u8): HttpError;
    fn deinit(_: auto);
    fn isError(): bool;
    fn status(): StatusCode;
    fn setStatus(_: auto, code: StatusCode);
    fn withStatus(code: StatusCode): HttpError;
    fn withTypeName(name: &[]u8): HttpError;
    fn message(): &[]u8;
    fn typeName(): (&[]u8)?;
    fn isKind(k: ErrorKind): bool;
    fn isClientError(): bool;
    fn isServerError(): bool;
    fn formatTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export fn HttpResult(comptime T: type): type;
export class VoidResult {
    ok: bool,
    err: HttpError,
    fn success(): VoidResult;
    fn fail(e: HttpError): VoidResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn ensure(cond: bool, status_code: StatusCode, msg: &[]u8): VoidResult;
export fn ensureEqStr(a: &[]u8, b: &[]u8, status_code: StatusCode, msg: &[]u8): VoidResult;
export fn bail(status_code: StatusCode, msg: &[]u8): HttpError;
export enum StatusCode {
    Continue = 100,
    SwitchingProtocols = 101,
    Processing = 102,
    EarlyHints = 103,
    Ok = 200,
    Created = 201,
    Accepted = 202,
    NonAuthoritativeInformation = 203,
    NoContent = 204,
    ResetContent = 205,
    PartialContent = 206,
    MultiStatus = 207,
    AlreadyReported = 208,
    ImUsed = 226,
    MultipleChoice = 300,
    MovedPermanently = 301,
    Found = 302,
    SeeOther = 303,
    NotModified = 304,
    UseProxy = 305,
    TemporaryRedirect = 307,
    PermanentRedirect = 308,
    BadRequest = 400,
    Unauthorized = 401,
    PaymentRequired = 402,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    NotAcceptable = 406,
    ProxyAuthenticationRequired = 407,
    RequestTimeout = 408,
    Conflict = 409,
    Gone = 410,
    LengthRequired = 411,
    PreconditionFailed = 412,
    PayloadTooLarge = 413,
    UriTooLong = 414,
    UnsupportedMediaType = 415,
    RequestedRangeNotSatisfiable = 416,
    ExpectationFailed = 417,
    ImATeapot = 418,
    MisdirectedRequest = 421,
    UnprocessableEntity = 422,
    Locked = 423,
    FailedDependency = 424,
    TooEarly = 425,
    UpgradeRequired = 426,
    PreconditionRequired = 428,
    TooManyRequests = 429,
    RequestHeaderFieldsTooLarge = 431,
    UnavailableForLegalReasons = 451,
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateway = 502,
    ServiceUnavailable = 503,
    GatewayTimeout = 504,
    HttpVersionNotSupported = 505,
    VariantAlsoNegotiates = 506,
    InsufficientStorage = 507,
    LoopDetected = 508,
    NotExtended = 510,
    NetworkAuthenticationRequired = 511
}

export enum Method {
    Acl,
    BaselineControl,
    Bind,
    Checkin,
    Checkout,
    Connect,
    Copy,
    Delete,
    Get,
    Head,
    Label,
    Link,
    Lock,
    Merge,
    MkActivity,
    MkCalendar,
    MkCol,
    MkRedirectRef,
    MkWorkspace,
    Move,
    Options,
    OrderPatch,
    Patch,
    Post,
    Pri,
    PropFind,
    PropPatch,
    Put,
    Rebind,
    Report,
    Search,
    Trace,
    Unbind,
    Uncheckout,
    Unlink,
    Unlock,
    Update,
    UpdateRedirectRef,
    VersionControl
}

export enum Version {
    Http0_9 = 0,
    Http1_0 = 1,
    Http1_1 = 2,
    Http2_0 = 3,
    Http3_0 = 4
}

export class ExtensionEntry {
    type_id: &[]u8,
    ptr: &mut anyopaque,
}

export class Extensions {
    entries: std.ArrayList(ExtensionEntry),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Extensions;
    fn deinit(_: auto);
    fn insert(_: auto, type_id: &[]u8, ptr: &mut anyopaque): !(&mut anyopaque)?;
    fn get(type_id: &[]u8): (&mut anyopaque)?;
    fn remove(_: auto, type_id: &[]u8): (&mut anyopaque)?;
    fn contains(type_id: &[]u8): bool;
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn isTchar(b: u8): bool;
export fn isVchar(b: u8): bool;
export fn isObsText(b: u8): bool;
export fn isOws(b: u8): bool;
export fn isQdtext(b: u8): bool;
export fn isValidToken(s: &[]u8): bool;
export fn isValidHeaderValue(s: &[]u8): bool;
export fn trimOws(s: &[]u8): &[]u8;
export class ParsedSpan {
    value: &[]u8,
    rest: &[]u8,
}

export fn parseQuotedString(allocator: std.mem.Allocator, input: &[]u8, out: &mut std.ArrayList(u8)): (&[]u8)?;
export fn parseToken(input: &[]u8): ParsedSpan?;
export fn parseQuality(raw: &[]u8): f32?;
export class WeightedItem {
    item: &[]u8,
    quality: f32?,
}

export fn parseWeightedItem(raw: &[]u8): WeightedItem?;
export fn appendQualityParam(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), q: f32?): !void;
export fn parseU64(raw: &[]u8): u64?;
export fn appendU64(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: u64): !void;
export class HttpDateTime {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn init(year: u16, month: u8, day: u8, hour: u8, minute: u8, second: u8): HttpDateTime?;
    fn fromUnixSeconds(secs: i64): HttpDateTime;
    fn toUnixSeconds(): i64;
    fn weekday(): u8;
    fn cmp(other: HttpDateTime): i8;
    fn eql(other: HttpDateTime): bool;
    fn formatImf(buf: &mut [32]u8): &[]u8;
    fn parse(raw: &[]u8): HttpDateTime?;
}

export fn parseHttpDate(raw: &[]u8): HttpDateTime?;
export fn fmtHttpDate(dt: HttpDateTime, buf: &mut [32]u8): &[]u8;
export class HeaderName {
    data: []u8,
    owned: bool,
    allocator: std.mem.Allocator?,
    fn fromStr(allocator: std.mem.Allocator, raw: &[]u8): HeaderName?;
    fn fromStatic(literal: &[]u8): HeaderName;
    fn deinit(_: auto);
    fn asStr(): &[]u8;
    fn eql(other: HeaderName): bool;
    fn eqlStr(other: &[]u8): bool;
    fn clone(allocator: std.mem.Allocator): !HeaderName;
}

export class HeaderValue {
    data: []u8,
    owned: bool,
    allocator: std.mem.Allocator?,
    fn fromStr(allocator: std.mem.Allocator, raw: &[]u8): HeaderValue?;
    fn fromStatic(literal: &[]u8): HeaderValue;
    fn deinit(_: auto);
    fn asStr(): &[]u8;
    fn eql(other: HeaderValue): bool;
    fn eqlStr(other: &[]u8): bool;
    fn clone(allocator: std.mem.Allocator): !HeaderValue;
}

export class HeaderValues {
    items: std.ArrayList(HeaderValue),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): HeaderValues;
    fn fromSingle(allocator: std.mem.Allocator, val: HeaderValue): !HeaderValues;
    fn deinit(_: auto);
    fn append(_: auto, val: HeaderValue): !void;
    fn first(): HeaderValue?;
    fn last(): HeaderValue?;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): HeaderValue?;
    fn joinComma(allocator: std.mem.Allocator): ![]u8;
    fn clone(allocator: std.mem.Allocator): !HeaderValues;
}

export class HeaderEntry {
    name: HeaderName,
    values: HeaderValues,
}

export class Headers {
    entries: std.ArrayList(HeaderEntry),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Headers;
    fn deinit(_: auto);
    fn findIndex(name: &[]u8): usize?;
    fn insert(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn append(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn get(_: auto, name: &[]u8): (&HeaderValues)?;
    fn getMut(_: auto, name: &[]u8): (&mut HeaderValues)?;
    fn getStr(name: &[]u8): (&[]u8)?;
    fn getFirstStr(name: &[]u8): (&[]u8)?;
    fn remove(_: auto, name: &[]u8): bool;
    fn contains(name: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn clone(allocator: std.mem.Allocator): !Headers;
    fn writeHttp1(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class MimeParam {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MimeParam;
}

export class Mime {
    basetype_str: []u8,
    subtype_str: []u8,
    essence_str: []u8,
    params: std.ArrayList(MimeParam),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Mime?;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Mime;
    fn basetype(): &[]u8;
    fn subtype(): &[]u8;
    fn essence(): &[]u8;
    fn param(name: &[]u8): (&[]u8)?;
    fn charset(): (&[]u8)?;
    fn setParam(_: auto, name: &[]u8, value: &[]u8): !void;
    fn removeParam(_: auto, name: &[]u8): bool;
    fn matches(other: Mime): bool;
    fn eqlEssence(other: Mime): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn fromExtension(allocator: std.mem.Allocator, ext: &[]u8): Mime?;
}

export fn mimeStrFromExtension(raw_ext: &[]u8): (&[]u8)?;
export class Body {
    buf: std.ArrayList(u8),
    read_pos: usize,
    mime_type: Mime?,
    known_len: usize?,
    allocator: std.mem.Allocator,
    fn empty(allocator: std.mem.Allocator): Body;
    fn fromBytes(allocator: std.mem.Allocator, bytes: &[]u8): !Body;
    fn fromString(allocator: std.mem.Allocator, text: &[]u8): !Body;
    fn fromJsonStr(allocator: std.mem.Allocator, json_text: &[]u8): !Body;
    fn fromFormStr(allocator: std.mem.Allocator, form_text: &[]u8): !Body;
    fn deinit(_: auto);
    fn len(): usize?;
    fn isEmpty(): bool;
    fn mime(_: auto): (&Mime)?;
    fn setMime(_: auto, m: Mime);
    fn setMimeStr(_: auto, raw: &[]u8): bool;
    fn asBytes(): &[]u8;
    fn remainingBytes(): &[]u8;
    fn read(_: auto, dst: []u8): usize;
    fn rewind(_: auto);
    fn appendBytes(_: auto, chunk: &[]u8): !void;
    fn intoBytes(_: auto): ![]u8;
    fn clone(allocator: std.mem.Allocator): !Body;
}

export class Trailers {
    headers: Headers,
    fn init(allocator: std.mem.Allocator): Trailers;
    fn deinit(_: auto);
    fn insert(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn append(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn getStr(name: &[]u8): (&[]u8)?;
    fn remove(_: auto, name: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export enum AuthenticationScheme {
    Basic,
    Bearer,
    Digest,
    Hoba,
    Mutual,
    Negotiate,
    OAuth,
    ScramSha1,
    ScramSha256,
    Vapid
}

export class Authorization {
    scheme_val: AuthenticationScheme,
    param_str: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, sch: AuthenticationScheme, p: &[]u8): !Authorization;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Authorization?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Authorization?;
    fn deinit(_: auto);
    fn scheme(): AuthenticationScheme;
    fn param(): &[]u8;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class BasicAuth {
    user_str: []u8,
    pass_str: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, user: &[]u8, pass: &[]u8): !BasicAuth;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): BasicAuth?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): BasicAuth?;
    fn deinit(_: auto);
    fn username(): &[]u8;
    fn password(): &[]u8;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class WwwAuthenticate {
    scheme_val: AuthenticationScheme,
    realm_str: []u8,
    charset_utf8: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, sch: AuthenticationScheme, rlm: &[]u8): !WwwAuthenticate;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): WwwAuthenticate?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): WwwAuthenticate?;
    fn deinit(_: auto);
    fn scheme(): AuthenticationScheme;
    fn realm(): &[]u8;
    fn isUtf8(): bool;
    fn setUtf8(_: auto, enabled: bool);
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class Age {
    secs: u64,
    fn init(secs_in: u64): Age;
    fn parse(raw: &[]u8): Age?;
    fn fromHeaders(headers: &Headers): Age?;
    fn seconds(): u64;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class Expires {
    date: HttpDateTime,
    fn init(date: HttpDateTime): Expires;
    fn parse(raw: &[]u8): Expires?;
    fn fromHeaders(headers: &Headers): Expires?;
    fn isExpired(now: HttpDateTime): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export enum CacheDirectiveKind {
    MaxAge,
    MaxStale,
    MinFresh,
    NoCache,
    NoStore,
    NoTransform,
    OnlyIfCached,
    MustRevalidate,
    Public,
    Private,
    ProxyRevalidate,
    SMaxAge,
    Immutable,
    StaleWhileRevalidate,
    StaleIfError
}

export class CacheDirective {
    kind: CacheDirectiveKind,
    seconds: u64?,
    fn maxAge(secs: u64): CacheDirective;
    fn maxStale(secs: u64?): CacheDirective;
    fn minFresh(secs: u64): CacheDirective;
    fn sMaxAge(secs: u64): CacheDirective;
    fn staleWhileRevalidate(secs: u64): CacheDirective;
    fn staleIfError(secs: u64): CacheDirective;
    fn noCache(): CacheDirective;
    fn noStore(): CacheDirective;
    fn noTransform(): CacheDirective;
    fn onlyIfCached(): CacheDirective;
    fn mustRevalidate(): CacheDirective;
    fn publicDir(): CacheDirective;
    fn privateDir(): CacheDirective;
    fn proxyRevalidate(): CacheDirective;
    fn immutable(): CacheDirective;
    fn parse(raw: &[]u8): CacheDirective?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class CacheControl {
    directives: std.ArrayList(CacheDirective),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CacheControl;
    fn deinit(_: auto);
    fn push(_: auto, dir: CacheDirective): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn maxAge(): u64?;
    fn containsKind(k: CacheDirectiveKind): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): CacheControl?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): CacheControl?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export enum ClearSiteDataDirective {
    Cache,
    Cookies,
    Storage,
    ExecutionContexts,
    All
}

export class ClearSiteData {
    directives: std.ArrayList(ClearSiteDataDirective),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ClearSiteData;
    fn deinit(_: auto);
    fn push(_: auto, dir: ClearSiteDataDirective): !void;
    fn contains(dir: ClearSiteDataDirective): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): ClearSiteData?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ClearSiteData?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ETag {
    tag_str: []u8,
    weak: bool,
    allocator: std.mem.Allocator,
    fn strong(allocator: std.mem.Allocator, tag_in: &[]u8): !ETag;
    fn weakTag(allocator: std.mem.Allocator, tag_in: &[]u8): !ETag;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): ETag?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ETag?;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !ETag;
    fn tag(): &[]u8;
    fn isWeak(): bool;
    fn isStrong(): bool;
    fn strongEq(other: ETag): bool;
    fn weakEq(other: ETag): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ETagList {
    is_any: bool,
    tags: std.ArrayList(ETag),
    allocator: std.mem.Allocator,
    fn any(allocator: std.mem.Allocator): ETagList;
    fn init(allocator: std.mem.Allocator): ETagList;
    fn deinit(_: auto);
    fn push(_: auto, etag: ETag): !void;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): ETagList?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
}

export class IfMatch {
    list: ETagList,
    fn any(allocator: std.mem.Allocator): IfMatch;
    fn init(allocator: std.mem.Allocator): IfMatch;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): IfMatch?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): IfMatch?;
    fn deinit(_: auto);
    fn matches(etag: ETag): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class IfNoneMatch {
    list: ETagList,
    fn any(allocator: std.mem.Allocator): IfNoneMatch;
    fn init(allocator: std.mem.Allocator): IfNoneMatch;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): IfNoneMatch?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): IfNoneMatch?;
    fn deinit(_: auto);
    fn matches(etag: ETag): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class IfModifiedSince {
    date: HttpDateTime,
    fn init(date: HttpDateTime): IfModifiedSince;
    fn parse(raw: &[]u8): IfModifiedSince?;
    fn fromHeaders(headers: &Headers): IfModifiedSince?;
    fn isModified(last_modified: HttpDateTime): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class IfUnmodifiedSince {
    date: HttpDateTime,
    fn init(date: HttpDateTime): IfUnmodifiedSince;
    fn parse(raw: &[]u8): IfUnmodifiedSince?;
    fn fromHeaders(headers: &Headers): IfUnmodifiedSince?;
    fn isUnmodified(last_modified: HttpDateTime): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class LastModified {
    date: HttpDateTime,
    fn init(date: HttpDateTime): LastModified;
    fn parse(raw: &[]u8): LastModified?;
    fn fromHeaders(headers: &Headers): LastModified?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class Vary {
    is_any: bool,
    names: std.ArrayList(HeaderName),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Vary;
    fn any(allocator: std.mem.Allocator): Vary;
    fn deinit(_: auto);
    fn push(_: auto, name: &[]u8): !bool;
    fn contains(name: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Vary?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Vary?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export enum Encoding {
    Gzip,
    Deflate,
    Brotli,
    Zstd,
    Identity,
    Compress,
    Any
}

export class EncodingProposal {
    encoding: Encoding,
    quality: f32?,
    fn init(encoding: Encoding, quality: f32?): EncodingProposal;
    fn weight(): f32;
    fn parse(raw: &[]u8): EncodingProposal?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class AcceptEncoding {
    entries: std.ArrayList(EncodingProposal),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AcceptEncoding;
    fn deinit(_: auto);
    fn push(_: auto, proposal: EncodingProposal): !void;
    fn sort(_: auto);
    fn negotiate(available: &[]Encoding): Encoding?;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): AcceptEncoding?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): AcceptEncoding?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ContentEncoding {
    encoding: Encoding,
    fn init(encoding: Encoding): ContentEncoding;
    fn parse(raw: &[]u8): ContentEncoding?;
    fn fromHeaders(headers: &Headers): ContentEncoding?;
    fn apply(headers: &mut Headers): !void;
}

export class MediaTypeProposal {
    mime: Mime,
    quality: f32?,
    fn init(mime: Mime, quality: f32?): MediaTypeProposal;
    fn deinit(_: auto);
    fn weight(): f32;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): MediaTypeProposal?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class Accept {
    entries: std.ArrayList(MediaTypeProposal),
    wildcard: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Accept;
    fn deinit(_: auto);
    fn push(_: auto, proposal: MediaTypeProposal): !void;
    fn setWildcard(_: auto, enabled: bool);
    fn sort(_: auto);
    fn negotiate(available: &[]&[]u8): (&[]u8)?;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Accept?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Accept?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ContentLength {
    length: u64,
    fn init(length: u64): ContentLength;
    fn parse(raw: &[]u8): ContentLength?;
    fn fromHeaders(headers: &Headers): ContentLength?;
    fn len(): u64;
    fn isEmpty(): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ContentLocation {
    location_str: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, loc: &[]u8): !ContentLocation;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ContentLocation?;
    fn deinit(_: auto);
    fn location(): &[]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ContentType {
    mime: Mime,
    fn init(mime: Mime): ContentType;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): ContentType?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ContentType?;
    fn deinit(_: auto);
    fn apply(headers: &mut Headers): !void;
}

export enum TransferCoding {
    Chunked,
    Compress,
    Deflate,
    Gzip,
    Identity,
    Trailers
}

export class TransferEncoding {
    coding: TransferCoding,
    fn init(coding: TransferCoding): TransferEncoding;
    fn parse(raw: &[]u8): TransferEncoding?;
    fn fromHeaders(headers: &Headers): TransferEncoding?;
    fn apply(headers: &mut Headers): !void;
}

export class TransferEncodingProposal {
    coding: TransferCoding,
    quality: f32?,
    fn init(coding: TransferCoding, quality: f32?): TransferEncodingProposal;
    fn weight(): f32;
    fn parse(raw: &[]u8): TransferEncodingProposal?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class Te {
    entries: std.ArrayList(TransferEncodingProposal),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Te;
    fn deinit(_: auto);
    fn push(_: auto, prop: TransferEncodingProposal): !void;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Te?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Te?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class Forwarded {
    by_val: ([]u8)?,
    for_val: ([]u8)?,
    host_val: ([]u8)?,
    proto_val: ([]u8)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Forwarded;
    fn deinit(_: auto);
    fn setBy(_: auto, v: &[]u8): !void;
    fn setForwardedFor(_: auto, v: &[]u8): !void;
    fn setHost(_: auto, v: &[]u8): !void;
    fn setProto(_: auto, v: &[]u8): !void;
    fn by(): (&[]u8)?;
    fn forwardedFor(): (&[]u8)?;
    fn host(): (&[]u8)?;
    fn proto(): (&[]u8)?;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Forwarded?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Forwarded?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class CspDirectiveEntry {
    directive: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ContentSecurityPolicy {
    entries: std.ArrayList(CspDirectiveEntry),
    report_only: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ContentSecurityPolicy;
    fn deinit(_: auto);
    fn setReportOnly(_: auto, ro: bool);
    fn pushDirective(_: auto, directive: &[]u8, value: &[]u8): !void;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export fn applyDefaultSecurityHeaders(headers: &mut Headers): !void;
export class TimingAllowOrigin {
    allow_all: bool,
    origins: std.ArrayList([]u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): TimingAllowOrigin;
    fn all(allocator: std.mem.Allocator): TimingAllowOrigin;
    fn deinit(_: auto);
    fn push(_: auto, origin: &[]u8): !void;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class Allow {
    methods: std.ArrayList(Method),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Allow;
    fn deinit(_: auto);
    fn push(_: auto, m: Method): !void;
    fn contains(m: Method): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): Allow?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Allow?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class DateHeader {
    date: HttpDateTime,
    fn init(date: HttpDateTime): DateHeader;
    fn parse(raw: &[]u8): DateHeader?;
    fn fromHeaders(headers: &Headers): DateHeader?;
    fn apply(headers: &mut Headers): !void;
}

export class Expect {
    is_continue: bool,
    fn expectContinue(): Expect;
    fn parse(raw: &[]u8): Expect?;
    fn fromHeaders(headers: &Headers): Expect?;
    fn apply(headers: &mut Headers): !void;
}

export class Referer {
    url_str: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, url_in: &[]u8): !Referer;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): Referer?;
    fn deinit(_: auto);
    fn url(): &[]u8;
    fn apply(headers: &mut Headers): !void;
}

export class RetryAfter {
    delay_seconds: u64?,
    date: HttpDateTime?,
    fn fromSeconds(secs: u64): RetryAfter;
    fn fromDate(dt: HttpDateTime): RetryAfter;
    fn parse(raw: &[]u8): RetryAfter?;
    fn fromHeaders(headers: &Headers): RetryAfter?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class SourceMap {
    url_str: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, url_in: &[]u8): !SourceMap;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): SourceMap?;
    fn deinit(_: auto);
    fn url(): &[]u8;
    fn apply(headers: &mut Headers): !void;
}

export class TraceContext {
    version: u8,
    trace_id: [32]u8,
    parent_id: [16]u8,
    flags: u8,
    tracestate: ([]u8)?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): TraceContext?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): TraceContext?;
    fn deinit(_: auto);
    fn isSampled(): bool;
    fn setSampled(_: auto, sampled: bool);
    fn toTraceparent(buf: &mut [55]u8): &[]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ServerTimingMetric {
    name: []u8,
    duration_ms: f64?,
    description: ([]u8)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, name: &[]u8, duration_ms: f64?, desc: (&[]u8)?): !ServerTimingMetric;
    fn deinit(_: auto);
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class ServerTiming {
    metrics: std.ArrayList(ServerTimingMetric),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ServerTiming;
    fn deinit(_: auto);
    fn push(_: auto, metric: ServerTimingMetric): !void;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class UpgradeConnection {
    protocol: []u8,
    fd: i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, protocol: &[]u8, fd: i32): !UpgradeConnection;
    fn deinit(_: auto);
}

export class Request {
    method_val: Method,
    url_str: []u8,
    version_val: Version?,
    headers: Headers,
    body: Body,
    extensions: Extensions,
    peer_addr_str: ([]u8)?,
    local_addr_str: ([]u8)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, m: Method, url_in: &[]u8): !Request;
    fn get(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn head(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn post(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn put(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn delete(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn patch(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn options(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn connect(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn trace(allocator: std.mem.Allocator, url_in: &[]u8): !Request;
    fn deinit(_: auto);
    fn method(): Method;
    fn setMethod(_: auto, m: Method);
    fn url(): &[]u8;
    fn setUrl(_: auto, new_url: &[]u8): !void;
    fn version(): Version?;
    fn setVersion(_: auto, v: Version?);
    fn headerStr(name: &[]u8): (&[]u8)?;
    fn header(_: auto, name: &[]u8): (&HeaderValues)?;
    fn insertHeader(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn appendHeader(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn removeHeader(_: auto, name: &[]u8): bool;
    fn contentType(allocator: std.mem.Allocator): Mime?;
    fn setContentType(_: auto, mime: Mime): !void;
    fn host(): (&[]u8)?;
    fn setBody(_: auto, new_body: Body): !void;
    fn setBodyString(_: auto, text: &[]u8): !void;
    fn setBodyBytes(_: auto, bytes: &[]u8): !void;
    fn setBodyJsonStr(_: auto, json_text: &[]u8): !void;
    fn bodyBytes(): &[]u8;
    fn takeBody(_: auto): Body;
    fn len(): usize?;
    fn isEmpty(): bool;
    fn peerAddr(): (&[]u8)?;
    fn setPeerAddr(_: auto, addr: &[]u8): !void;
    fn localAddr(): (&[]u8)?;
    fn setLocalAddr(_: auto, addr: &[]u8): !void;
    fn query(): (&[]u8)?;
    fn writeHttp1Head(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class Response {
    status_val: StatusCode,
    version_val: Version?,
    headers: Headers,
    body: Body,
    extensions: Extensions,
    err_val: HttpError?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, st: StatusCode): Response;
    fn ok(allocator: std.mem.Allocator): Response;
    fn created(allocator: std.mem.Allocator): Response;
    fn noContent(allocator: std.mem.Allocator): Response;
    fn badRequest(allocator: std.mem.Allocator): Response;
    fn unauthorized(allocator: std.mem.Allocator): Response;
    fn forbidden(allocator: std.mem.Allocator): Response;
    fn notFound(allocator: std.mem.Allocator): Response;
    fn internalServerError(allocator: std.mem.Allocator): Response;
    fn redirect(allocator: std.mem.Allocator, st: StatusCode, location: &[]u8): !Response;
    fn deinit(_: auto);
    fn status(): StatusCode;
    fn setStatus(_: auto, s: StatusCode);
    fn version(): Version?;
    fn setVersion(_: auto, v: Version?);
    fn headerStr(name: &[]u8): (&[]u8)?;
    fn header(_: auto, name: &[]u8): (&HeaderValues)?;
    fn insertHeader(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn appendHeader(_: auto, name: &[]u8, value: &[]u8): !bool;
    fn removeHeader(_: auto, name: &[]u8): bool;
    fn contentType(allocator: std.mem.Allocator): Mime?;
    fn setContentType(_: auto, mime: Mime): !void;
    fn setBody(_: auto, new_body: Body): !void;
    fn setBodyString(_: auto, text: &[]u8): !void;
    fn setBodyBytes(_: auto, bytes: &[]u8): !void;
    fn setBodyJsonStr(_: auto, json_text: &[]u8): !void;
    fn bodyBytes(): &[]u8;
    fn takeBody(_: auto): Body;
    fn len(): usize?;
    fn isEmpty(): bool;
    fn getError(_: auto): (&HttpError)?;
    fn setError(_: auto, e: HttpError);
    fn writeHttp1Head(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export enum SameSite {
    Strict,
    Lax,
    None
}

export class Cookie {
    name_str: []u8,
    value_str: []u8,
    path_str: ([]u8)?,
    domain_str: ([]u8)?,
    expires_val: HttpDateTime?,
    max_age_secs: i64?,
    secure_flag: bool,
    http_only_flag: bool,
    same_site_val: SameSite?,
    partitioned_flag: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, c_name: &[]u8, c_val: &[]u8): !Cookie;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Cookie;
    fn name(): &[]u8;
    fn value(): &[]u8;
    fn setValue(_: auto, new_val: &[]u8): !void;
    fn path(): (&[]u8)?;
    fn setPath(_: auto, p: &[]u8): !void;
    fn domain(): (&[]u8)?;
    fn setDomain(_: auto, d: &[]u8): !void;
    fn expires(): HttpDateTime?;
    fn setExpires(_: auto, dt: HttpDateTime?);
    fn maxAge(): i64?;
    fn setMaxAge(_: auto, secs: i64?);
    fn isSecure(): bool;
    fn setSecure(_: auto, s: bool);
    fn isHttpOnly(): bool;
    fn setHttpOnly(_: auto, h: bool);
    fn sameSite(): SameSite?;
    fn setSameSite(_: auto, ss: SameSite?);
    fn isPartitioned(): bool;
    fn setPartitioned(_: auto, p: bool);
    fn makeRemoval(_: auto): !void;
    fn toPairString(allocator: std.mem.Allocator): ![]u8;
    fn toSetCookieHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn applySetCookie(headers: &mut Headers): !void;
    fn parseSetCookie(allocator: std.mem.Allocator, raw: &[]u8): Cookie?;
}

export class CookieJar {
    cookies: std.ArrayList(Cookie),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CookieJar;
    fn deinit(_: auto);
    fn add(_: auto, c: Cookie): !void;
    fn get(_: auto, c_name: &[]u8): (&Cookie)?;
    fn getValue(c_name: &[]u8): (&[]u8)?;
    fn remove(_: auto, c_name: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn parseCookieHeader(_: auto, raw: &[]u8): !void;
    fn fromRequestHeaders(allocator: std.mem.Allocator, headers: &mut Headers): !CookieJar;
    fn fromResponseHeaders(allocator: std.mem.Allocator, headers: &mut Headers): !CookieJar;
    fn toCookieHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn applyToRequestHeaders(headers: &mut Headers): !void;
}

export class OriginHeader {
    raw_str: []u8,
    is_null_origin: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, origin_in: &[]u8): !OriginHeader;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): OriginHeader?;
    fn deinit(_: auto);
    fn asStr(): &[]u8;
    fn isNull(): bool;
    fn eqlStr(other: &[]u8): bool;
    fn apply(headers: &mut Headers): !void;
}

export class AccessControlAllowOrigin {
    allow_any: bool,
    origin_str: ([]u8)?,
    allocator: std.mem.Allocator,
    fn any(allocator: std.mem.Allocator): AccessControlAllowOrigin;
    fn exact(allocator: std.mem.Allocator, origin_in: &[]u8): !AccessControlAllowOrigin;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): AccessControlAllowOrigin?;
    fn deinit(_: auto);
    fn isAny(): bool;
    fn asStr(): &[]u8;
    fn allowsOrigin(origin_in: &[]u8): bool;
    fn apply(headers: &mut Headers): !void;
}

export class AccessControlAllowMethods {
    allow_any: bool,
    methods: std.ArrayList(Method),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AccessControlAllowMethods;
    fn any(allocator: std.mem.Allocator): AccessControlAllowMethods;
    fn deinit(_: auto);
    fn push(_: auto, m: Method): !void;
    fn contains(m: Method): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): AccessControlAllowMethods?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): AccessControlAllowMethods?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class CorsHeaderList {
    allow_any: bool,
    names: std.ArrayList([]u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CorsHeaderList;
    fn any(allocator: std.mem.Allocator): CorsHeaderList;
    fn deinit(_: auto);
    fn push(_: auto, hname: &[]u8): !void;
    fn contains(hname: &[]u8): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): CorsHeaderList?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
}

export class CorsPolicy {
    allow_origin: AccessControlAllowOrigin,
    allow_methods: AccessControlAllowMethods,
    allow_headers: CorsHeaderList,
    expose_headers: CorsHeaderList,
    allow_credentials: bool,
    max_age_secs: u64?,
    allocator: std.mem.Allocator,
    fn permissive(allocator: std.mem.Allocator): !CorsPolicy;
    fn deinit(_: auto);
    fn isPreflightAllowed(req_origin: &[]u8, req_method: Method, req_headers: (&[]u8)?): bool;
    fn applyToResponse(res_headers: &mut Headers): !void;
}

export fn parseAccessControlRequestMethod(headers: &Headers): Method?;
export fn parseAccessControlMaxAge(headers: &Headers): u64?;
export fn parseAccessControlRequestHeaders(allocator: std.mem.Allocator, headers: &Headers): CorsHeaderList?;
export enum AcceptRanges {
    Bytes,
    None
}

export enum ByteRangeKind {
    FromTo,
    From,
    Suffix
}

export class ResolvedByteRange {
    start: u64,
    end: u64,
    fn length(): u64;
}

export class ByteRangeSpec {
    kind: ByteRangeKind,
    start: u64,
    end: u64,
    fn fromTo(start: u64, end: u64): ByteRangeSpec?;
    fn fromOffset(start: u64): ByteRangeSpec;
    fn suffix(count: u64): ByteRangeSpec;
    fn parse(raw: &[]u8): ByteRangeSpec?;
    fn resolve(total_len: u64): ResolvedByteRange?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class RangeHeader {
    specs: std.ArrayList(ByteRangeSpec),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): RangeHeader;
    fn deinit(_: auto);
    fn push(_: auto, spec: ByteRangeSpec): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): RangeHeader?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): RangeHeader?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ContentRange {
    range: ResolvedByteRange?,
    complete_length: u64?,
    fn bytes(start: u64, end: u64, complete_len: u64?): ContentRange?;
    fn unsatisfied(complete_len: u64): ContentRange;
    fn parse(raw: &[]u8): ContentRange?;
    fn fromHeaders(headers: &Headers): ContentRange?;
    fn isUnsatisfied(): bool;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class IfRange {
    etag_val: ETag?,
    date_val: HttpDateTime?,
    fn fromETag(et: ETag): IfRange;
    fn fromDate(dt: HttpDateTime): IfRange;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): IfRange?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): IfRange?;
    fn deinit(_: auto);
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class LinkParam {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class LinkValue {
    uri_str: []u8,
    params: std.ArrayList(LinkParam),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, uri_in: &[]u8): !LinkValue;
    fn deinit(_: auto);
    fn uri(): &[]u8;
    fn setParam(_: auto, key: &[]u8, val: &[]u8): !void;
    fn param(key: &[]u8): (&[]u8)?;
    fn rel(): (&[]u8)?;
    fn title(): (&[]u8)?;
    fn mediaType(): (&[]u8)?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class LinkHeader {
    links: std.ArrayList(LinkValue),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): LinkHeader;
    fn deinit(_: auto);
    fn push(_: auto, lv: LinkValue): !void;
    fn len(): usize;
    fn findByRel(_: auto, rel_name: &[]u8): (&LinkValue)?;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): LinkHeader?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): LinkHeader?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export enum DispositionType {
    Inline,
    Attachment,
    FormData
}

export class ContentDisposition {
    kind: DispositionType,
    name_str: ([]u8)?,
    filename_str: ([]u8)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, kind: DispositionType): ContentDisposition;
    fn attachment(allocator: std.mem.Allocator, fname: &[]u8): !ContentDisposition;
    fn formData(allocator: std.mem.Allocator, field_name: &[]u8, fname: (&[]u8)?): !ContentDisposition;
    fn deinit(_: auto);
    fn setName(_: auto, n: &[]u8): !void;
    fn setFilename(_: auto, f: &[]u8): !void;
    fn name(): (&[]u8)?;
    fn filename(): (&[]u8)?;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): ContentDisposition?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ContentDisposition?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export fn findCrlf(data: &[]u8, start: usize): usize?;
export fn findHeaderEnd(data: &[]u8): usize?;
export fn parseHeaderLines(block: &[]u8, headers: &mut Headers): !bool;
export fn isChunkedTransfer(headers: &Headers): bool;
export fn shouldKeepAlive(ver: Version, headers: &Headers): bool;
export class DecodedChunkedBody {
    data: []u8,
    trailers: Trailers,
    bytes_consumed: usize,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn decodeChunkedBody(allocator: std.mem.Allocator, raw: &[]u8): !DecodedChunkedBody?;
export fn encodeChunkedBody(allocator: std.mem.Allocator, payload: &[]u8, chunk_size: usize, trailers: (&Trailers)?): ![]u8;
export fn parseHttp1Request(allocator: std.mem.Allocator, wire: &[]u8): !Request?;
export fn parseHttp1Response(allocator: std.mem.Allocator, wire: &[]u8): !Response?;
export fn encodeHttp1Request(allocator: std.mem.Allocator, req: &Request): ![]u8;
export fn encodeHttp1Response(allocator: std.mem.Allocator, res: &Response): ![]u8;
export fn percentEncode(allocator: std.mem.Allocator, input: &[]u8, form_space: bool): ![]u8;
export fn percentDecode(allocator: std.mem.Allocator, input: &[]u8, form_plus: bool): ![]u8;
export class QueryParam {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class QueryParams {
    pairs: std.ArrayList(QueryParam),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): QueryParams;
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !QueryParams;
    fn append(_: auto, key: &[]u8, val: &[]u8): !void;
    fn set(_: auto, key: &[]u8, val: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn remove(_: auto, key: &[]u8): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn encode(allocator: std.mem.Allocator): ![]u8;
}

export class HttpUrl {
    scheme_str: []u8,
    host_str: []u8,
    port_val: u16?,
    path_str: []u8,
    query_str: ([]u8)?,
    fragment_str: ([]u8)?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): HttpUrl?;
    fn deinit(_: auto);
    fn scheme(): &[]u8;
    fn host(): &[]u8;
    fn port(): u16?;
    fn portOrKnownDefault(): u16?;
    fn path(): &[]u8;
    fn query(): (&[]u8)?;
    fn fragment(): (&[]u8)?;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export enum CspDirectiveName {
    DefaultSrc,
    ScriptSrc,
    StyleSrc,
    ImgSrc,
    ConnectSrc,
    FontSrc,
    ObjectSrc,
    MediaSrc,
    FrameSrc,
    ChildSrc,
    WorkerSrc,
    FrameAncestors,
    FormAction,
    BaseUri,
    PluginTypes,
    Sandbox,
    ReportUri,
    ReportTo,
    UpgradeInsecureRequests,
    BlockAllMixedContent,
    RequireSriFor,
    NavigateTo,
    PrefetchSrc,
    ManifestSrc
}

export enum CspSourceKind {
    SelfOrigin,
    None,
    UnsafeInline,
    UnsafeEval,
    StrictDynamic,
    UnsafeHashes,
    ReportSample,
    Scheme,
    Nonce,
    Sha256,
    Sha384,
    Sha512,
    Host
}

export class CspSource {
    kind: CspSourceKind,
    raw_val: ([]u8)?,
    allocator: std.mem.Allocator,
    fn keyword(allocator: std.mem.Allocator, kind: CspSourceKind): CspSource;
    fn host(allocator: std.mem.Allocator, host_expr: &[]u8): !CspSource;
    fn scheme(allocator: std.mem.Allocator, scheme_expr: &[]u8): !CspSource;
    fn nonce(allocator: std.mem.Allocator, nonce_b64: &[]u8): !CspSource;
    fn sha256(allocator: std.mem.Allocator, digest_b64: &[]u8): !CspSource;
    fn deinit(_: auto);
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): CspSource?;
}

export class CspRule {
    directive: CspDirectiveName,
    sources: std.ArrayList(CspSource),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, dir: CspDirectiveName): CspRule;
    fn deinit(_: auto);
    fn addSource(_: auto, src: CspSource): !void;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class TypedCsp {
    rules: std.ArrayList(CspRule),
    report_only: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): TypedCsp;
    fn deinit(_: auto);
    fn addRule(_: auto, rule: CspRule): !void;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): TypedCsp?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export fn parseServerTiming(allocator: std.mem.Allocator, raw: &[]u8): ServerTiming?;
export fn parseServerTimingFromHeaders(allocator: std.mem.Allocator, headers: &Headers): ServerTiming?;
export class HeadersIter {
    entries: &[]HeaderEntry,
    index: usize,
    fn init(headers: &Headers): HeadersIter;
    fn next(_: auto): (&HeaderEntry)?;
    fn remaining(): usize;
}

export class HeaderNamesIter {
    entries: &[]HeaderEntry,
    index: usize,
    fn init(headers: &Headers): HeaderNamesIter;
    fn next(_: auto): (&[]u8)?;
}

export class HeaderValuesIter {
    entries: &[]HeaderEntry,
    entry_idx: usize,
    val_idx: usize,
    fn init(headers: &Headers): HeaderValuesIter;
    fn next(_: auto): (&[]u8)?;
}

export class ForwardedList {
    hops: std.ArrayList(Forwarded),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ForwardedList;
    fn deinit(_: auto);
    fn push(_: auto, hop: Forwarded): !void;
    fn len(): usize;
    fn clientIp(): (&[]u8)?;
    fn clientProto(): (&[]u8)?;
    fn clientHost(): (&[]u8)?;
    fn parseForwarded(allocator: std.mem.Allocator, raw: &[]u8): ForwardedList?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): ForwardedList?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
}

export class WeightedTag {
    tag: []u8,
    quality: f32?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, tag_in: &[]u8, q: f32?): !WeightedTag;
    fn deinit(_: auto);
    fn weight(): f32;
}

export class AcceptLanguage {
    entries: std.ArrayList(WeightedTag),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AcceptLanguage;
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): AcceptLanguage?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): AcceptLanguage?;
    fn negotiate(available: &[]&[]u8): (&[]u8)?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class AcceptCharset {
    entries: std.ArrayList(WeightedTag),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): AcceptCharset;
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): AcceptCharset?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): AcceptCharset?;
    fn apply(headers: &mut Headers): !void;
}

export class UpgradeChannel {
    conn: UpgradeConnection?,
    closed: bool,
    fn init(): UpgradeChannel;
    fn send(_: auto, c: UpgradeConnection): bool;
    fn recv(_: auto): UpgradeConnection?;
    fn close(_: auto);
}

export class MultipartPart {
    headers: Headers,
    body: []u8,
    field_name: ([]u8)?,
    file_name: ([]u8)?,
    content_type_str: ([]u8)?,
    allocator: std.mem.Allocator,
    fn textField(allocator: std.mem.Allocator, name_in: &[]u8, val: &[]u8): !MultipartPart;
    fn fileField(allocator: std.mem.Allocator, name_in: &[]u8, fname_in: &[]u8, ctype: &[]u8, data_in: &[]u8): !MultipartPart;
    fn deinit(_: auto);
    fn name(): (&[]u8)?;
    fn filename(): (&[]u8)?;
    fn contentType(): (&[]u8)?;
    fn data(): &[]u8;
}

export class MultipartForm {
    boundary_str: []u8,
    parts: std.ArrayList(MultipartPart),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, boundary_in: &[]u8): !MultipartForm;
    fn deinit(_: auto);
    fn boundary(): &[]u8;
    fn addPart(_: auto, part: MultipartPart): !void;
    fn addText(_: auto, name_in: &[]u8, val: &[]u8): !void;
    fn addFile(_: auto, name_in: &[]u8, fname_in: &[]u8, ctype: &[]u8, data: &[]u8): !void;
    fn len(): usize;
    fn findField(_: auto, name_in: &[]u8): (&MultipartPart)?;
    fn contentTypeHeader(allocator: std.mem.Allocator): ![]u8;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, boundary_in: &[]u8, body: &[]u8): !MultipartForm?;
}

export fn extractMultipartBoundary(allocator: std.mem.Allocator, content_type_header: &[]u8): ([]u8)?;
export enum SfBareKind {
    Integer,
    Decimal,
    String,
    Token,
    Boolean,
    ByteSeq
}

export class SfBareItem {
    kind: SfBareKind,
    int_val: i64,
    dec_val: f64,
    bool_val: bool,
    bytes_val: ([]u8)?,
    allocator: std.mem.Allocator?,
    fn integer(v: i64): SfBareItem;
    fn decimal(v: f64): SfBareItem;
    fn boolean(v: bool): SfBareItem;
    fn strItem(allocator: std.mem.Allocator, s: &[]u8): !SfBareItem;
    fn token(allocator: std.mem.Allocator, t: &[]u8): !SfBareItem;
    fn byteSeq(allocator: std.mem.Allocator, b: &[]u8): !SfBareItem;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class SfParam {
    key: []u8,
    value: SfBareItem,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SfItem {
    bare: SfBareItem,
    params: std.ArrayList(SfParam),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, bare: SfBareItem): SfItem;
    fn deinit(_: auto);
    fn setParam(_: auto, key: &[]u8, val: SfBareItem): !void;
    fn getParam(_: auto, key: &[]u8): (&SfBareItem)?;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
}

export class SfDictEntry {
    key: []u8,
    item: SfItem,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SfDict {
    entries: std.ArrayList(SfDictEntry),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): SfDict;
    fn deinit(_: auto);
    fn set(_: auto, key: &[]u8, item: SfItem): !void;
    fn get(_: auto, key: &[]u8): (&SfItem)?;
    fn len(): usize;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
}

export fn parseSfBareItem(allocator: std.mem.Allocator, raw: &[]u8): SfBareItem?;
export fn parseSfDict(allocator: std.mem.Allocator, raw: &[]u8): SfDict?;
export enum CacheStoreDecision {
    StorableShared,
    StorablePrivate,
    NotStorable
}

export fn evaluateResponseStoreability(allocator: std.mem.Allocator, req_method: Method, req_headers: &Headers, res_status: StatusCode, res_headers: &Headers): CacheStoreDecision;
export fn computeFreshnessLifetime(allocator: std.mem.Allocator, res_headers: &Headers, is_shared: bool): u64;
export fn computeCurrentAge(res_headers: &Headers, response_received_at: HttpDateTime, now: HttpDateTime): u64;
export enum FreshnessState {
    Fresh,
    StaleMustRevalidate,
    StaleCanServeWhileRevalidating,
    Stale
}

export fn evaluateFreshness(allocator: std.mem.Allocator, res_headers: &Headers, response_received_at: HttpDateTime, now: HttpDateTime, is_shared: bool): FreshnessState;
export fn matchesVary(allocator: std.mem.Allocator, cached_req_headers: &Headers, incoming_req_headers: &Headers, cached_res_headers: &Headers): bool;
export enum PreconditionOutcome {
    Proceed,
    NotModified,
    PreconditionFailed
}

export fn evaluatePreconditions(allocator: std.mem.Allocator, method: Method, req_headers: &Headers, current_etag: (&ETag)?, last_modified: HttpDateTime?): PreconditionOutcome;
export class HostHeader {
    hostname_str: []u8,
    port_val: u16?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, hname: &[]u8, p: u16?): !HostHeader;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): HostHeader?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): HostHeader?;
    fn deinit(_: auto);
    fn hostname(): &[]u8;
    fn port(): u16?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class StrictTransportSecurity {
    max_age_secs: u64,
    include_sub_domains: bool,
    preload: bool,
    fn init(max_age: u64, include_sub_domains: bool, preload: bool): StrictTransportSecurity;
    fn parse(raw: &[]u8): StrictTransportSecurity?;
    fn fromHeaders(headers: &Headers): StrictTransportSecurity?;
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export enum ReferrerPolicy {
    NoReferrer,
    NoReferrerWhenDowngrade,
    Origin,
    OriginWhenCrossOrigin,
    SameOrigin,
    StrictOrigin,
    StrictOriginWhenCrossOrigin,
    UnsafeUrl
}

export class WarningHeader {
    code: u16,
    agent: []u8,
    text: []u8,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, warn_code: u16, agent_in: &[]u8, text_in: &[]u8): !WarningHeader;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): WarningHeader?;
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): WarningHeader?;
    fn deinit(_: auto);
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class AltSvcEntry {
    protocol_id: []u8,
    authority: []u8,
    max_age: u64?,
    persist: bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, proto: &[]u8, auth: &[]u8, ma: u64?, persist: bool): !AltSvcEntry;
    fn deinit(_: auto);
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class ViaEntry {
    protocol_version: []u8,
    received_by: []u8,
    comment: ([]u8)?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, proto_ver: &[]u8, recv_by: &[]u8, comment_in: (&[]u8)?): !ViaEntry;
    fn deinit(_: auto);
    fn toHeaderValue(allocator: std.mem.Allocator): ![]u8;
    fn apply(headers: &mut Headers): !void;
}

export class SseEvent {
    id_str: ([]u8)?,
    event_str: ([]u8)?,
    data_str: []u8,
    retry_ms: u64?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, data_in: &[]u8): !SseEvent;
    fn deinit(_: auto);
    fn setId(_: auto, id_in: &[]u8): !void;
    fn setEvent(_: auto, ev_in: &[]u8): !void;
    fn setRetry(_: auto, ms: u64);
    fn id(): (&[]u8)?;
    fn event(): (&[]u8)?;
    fn data(): &[]u8;
    fn encode(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !SseEvent?;
}

export fn applySseHeaders(headers: &mut Headers): !void;
export fn getLastEventId(headers: &Headers): (&[]u8)?;
export class WebSocketHandshakeRequest {
    key: []u8,
    version: []u8,
    protocol: ([]u8)?,
    extensions: ([]u8)?,
    allocator: std.mem.Allocator,
    fn fromHeaders(allocator: std.mem.Allocator, headers: &Headers): WebSocketHandshakeRequest?;
    fn deinit(_: auto);
}

export fn applyWebSocketAcceptHeaders(headers: &mut Headers, accept_token: &[]u8, selected_protocol: (&[]u8)?): !void;
export fn containsTokenIgnoreCase(header_val: &[]u8, target: &[]u8): bool;
