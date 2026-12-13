// Type definitions for CP

export enum HttpMethods {
    HEAD,
    GET,
    POST,
    PUT,
    PATCH,
    OPTIONS,
    DELETE,
    CONNECT,
    TRACE,
    ALL
}

export enum ResponseType {
    Default,
    Basic,
    Cors,
    Error,
    Opaque,
    OpaqueRedirect
}

export enum DelayModeKind {
    Exact,
    Real,
    Infinite
}

export class DelayMode {
    kind: DelayModeKind,
    duration_ms: u64,
    fn exact(ms: u64): DelayMode;
    fn real(): DelayMode;
    fn infinite(): DelayMode;
    fn fromStr(s: &[]u8): DelayMode;
    fn isInfinite(): bool;
    fn isReal(): bool;
}

export enum UnhandledRequestStrategy {
    Bypass,
    Warn,
    Error,
    Custom
}

export enum NetworkReadyState {
    Disabled,
    Enabled
}

export class HeaderEntry {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HeaderEntry;
}

export class MswHeaders {
    entries: std.ArrayListUnmanaged(HeaderEntry),
    fn init(): MswHeaders;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MswHeaders;
    fn count(): usize;
    fn isEmpty(): bool;
    fn has(name: &[]u8): bool;
    fn get(name: &[]u8): (&[]u8)?;
    fn getCombined(alloc: std.mem.Allocator, name: &[]u8): !([]u8)?;
    fn set(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn append(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn appendCombined(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, alloc: std.mem.Allocator, name: &[]u8);
    fn getSetCookie(alloc: std.mem.Allocator): ![]&[]u8;
    fn formatWire(alloc: std.mem.Allocator): ![]u8;
    fn parseRaw(alloc: std.mem.Allocator, raw: &[]u8): !MswHeaders;
}

export class StringPair {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !StringPair;
}

export class PathParams {
    items: std.ArrayListUnmanaged(StringPair),
    fn init(): PathParams;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !PathParams;
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn append(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn has(key: &[]u8): bool;
    fn count(): usize;
    fn isEmpty(): bool;
}

export class MatchResult {
    matches: bool,
    params: PathParams,
    fn noMatch(): MatchResult;
    fn matched(params: PathParams): MatchResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum CookieSameSite {
    None,
    Lax,
    Strict
}

export class MswCookie {
    name: []u8,
    value: []u8,
    domain: []u8,
    path: []u8,
    max_age: i64?,
    expires: []u8,
    secure: bool,
    http_only: bool,
    same_site: CookieSameSite,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MswCookie;
    fn formatSetCookie(alloc: std.mem.Allocator): ![]u8;
    fn parseSetCookie(alloc: std.mem.Allocator, header_val: &[]u8): !MswCookie;
}

export class CookieMap {
    items: std.ArrayListUnmanaged(StringPair),
    fn init(): CookieMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CookieMap;
    fn set(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn count(): usize;
    fn parseCookieHeader(alloc: std.mem.Allocator, header_val: &[]u8): !CookieMap;
}

export class CookieStore {
    cookies: std.ArrayListUnmanaged(MswCookie),
    fn init(): CookieStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn count(): usize;
    fn set(_: auto, alloc: std.mem.Allocator, cookie: MswCookie): !void;
    fn addFromSetCookieHeader(_: auto, alloc: std.mem.Allocator, set_cookie_header: &[]u8, default_domain: &[]u8, default_path: &[]u8): !void;
    fn delete(_: auto, alloc: std.mem.Allocator, name: &[]u8, domain: &[]u8, path: &[]u8);
    fn getForRequest(alloc: std.mem.Allocator, host: &[]u8, path: &[]u8, is_secure: bool): !CookieMap;
    fn storeResponseCookies(_: auto, alloc: std.mem.Allocator, request_host: &[]u8, request_path: &[]u8, response: &MswResponse): !void;
}

export fn cookieDomainMatches(host: &[]u8, cookie_domain: &[]u8): bool;
export fn cookiePathMatches(req_path: &[]u8, cookie_path: &[]u8): bool;
export enum RequestCredentials {
    Omit,
    SameOrigin,
    Include
}

export class MswRequest {
    method: []u8,
    url: []u8,
    headers: MswHeaders,
    body: []u8,
    credentials: RequestCredentials,
    destination: []u8,
    referrer: []u8,
    keepalive: bool,
    fn init(alloc: std.mem.Allocator, method: &[]u8, url: &[]u8): !MswRequest;
    fn initWithBody(alloc: std.mem.Allocator, method: &[]u8, url: &[]u8, body: &[]u8): !MswRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MswRequest;
    fn setHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn appendHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn hasHeader(name: &[]u8): bool;
    fn setBody(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn setDestination(_: auto, alloc: std.mem.Allocator, dest: &[]u8): !void;
    fn text(): &[]u8;
    fn bytes(): &[]u8;
    fn getCookies(alloc: std.mem.Allocator): !CookieMap;
    fn isBypassed(): bool;
    fn serializeForLog(alloc: std.mem.Allocator): ![]u8;
}

export class HttpResponseInit {
    status: u16,
    status_text: &[]u8,
    response_type: ResponseType,
    headers: MswHeaders?,
}

export class MswResponse {
    status: u16,
    status_text: []u8,
    headers: MswHeaders,
    body: []u8,
    response_type: ResponseType,
    is_passthrough: bool,
    is_network_error: bool,
    is_default_content_type: bool,
    delay_ms: u64,
    fn init(alloc: std.mem.Allocator, status: u16, body: &[]u8): !MswResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MswResponse;
    fn ok(): bool;
    fn redirected(): bool;
    fn text(): &[]u8;
    fn bytes(): &[]u8;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn hasHeader(name: &[]u8): bool;
    fn setHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn appendHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn setStatusText(_: auto, alloc: std.mem.Allocator, text_val: &[]u8): !void;
    fn serializeForLog(alloc: std.mem.Allocator): ![]u8;
}

export class AcceptedMimeType {
    mime_type: []u8,
    quality: f64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn getAllAcceptedMimeTypes(alloc: std.mem.Allocator, accept_header: &[]u8): ![]AcceptedMimeType;
export class MultipartField {
    name: []u8,
    filename: []u8,
    content_type: []u8,
    data: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isFile(): bool;
}

export fn extractMultipartBoundary(content_type: &[]u8): (&[]u8)?;
export fn parseMultipartData(alloc: std.mem.Allocator, body: &[]u8, boundary: &[]u8): ![]MultipartField;
export enum LifeCycleEventKind {
    RequestStart,
    RequestMatch,
    RequestUnhandled,
    RequestEnd,
    ResponseMocked,
    ResponseBypass,
    UnhandledException
}

export class LifeCycleEventPayload {
    kind: LifeCycleEventKind,
    request_id: &[]u8,
    method: &[]u8,
    url: &[]u8,
    status: u16,
    error_message: &[]u8,
}

export class LifeCycleEventRecord {
    kind: LifeCycleEventKind,
    request_id: []u8,
    method: []u8,
    url: []u8,
    status: u16,
    error_message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LifeCycleListenerEntry {
    kind: LifeCycleEventKind,
    callback: LifeCycleListenerFn,
}

export class LifeCycleEvents {
    listeners: std.ArrayListUnmanaged(LifeCycleListenerEntry),
    history: std.ArrayListUnmanaged(LifeCycleEventRecord),
    record_history: bool,
    fn init(): LifeCycleEvents;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn on(_: auto, alloc: std.mem.Allocator, kind: LifeCycleEventKind, callback: LifeCycleListenerFn): !void;
    fn removeListener(_: auto, kind: LifeCycleEventKind, callback: LifeCycleListenerFn);
    fn removeAllListeners(_: auto, kind: LifeCycleEventKind?);
    fn listenerCount(kind: LifeCycleEventKind): usize;
    fn emit(_: auto, alloc: std.mem.Allocator, payload: LifeCycleEventPayload): !void;
    fn clearHistory(_: auto, alloc: std.mem.Allocator);
    fn countEvents(kind: LifeCycleEventKind): usize;
}

export fn getHttpStatusMessage(status: u16): &[]u8;
export fn getStatusCodeColor(status: u16): &[]u8;
export fn formatMswMessage(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;
export fn formatTimestamp(alloc: std.mem.Allocator, epoch_ms: u64, include_ms: bool): ![]u8;
export fn createRequestId(alloc: std.mem.Allocator, counter: u64): ![]u8;
export fn isStringEqual(a: &[]u8, b: &[]u8): bool;
export fn dupeLowercase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn dupeUppercase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn findSubslice(haystack: &[]u8, needle: &[]u8, start_pos: usize): usize?;
export fn parseUintDecimal(s: &[]u8): u64?;
export fn parseIntDecimal(s: &[]u8): i64?;
export fn appendUint(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), v: u64): !void;
export fn appendSignedInt(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), v: i64): !void;
export fn appendJsonEscapedString(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn extractJsonStringField(alloc: std.mem.Allocator, json_text: &[]u8, key: &[]u8): !([]u8)?;
export fn findJsonFieldRawValue(json_text: &[]u8, key: &[]u8): (&[]u8)?;
export fn skipJsonString(s: &[]u8, pos: usize): usize?;
export fn skipJsonValue(s: &[]u8, pos: usize): usize?;
export fn unescapeJsonString(alloc: std.mem.Allocator, inner: &[]u8): ![]u8;
export fn isValidJson(input: &[]u8): bool;
export class ParsedUrl {
    scheme: []u8,
    username: []u8,
    password: []u8,
    hostname: []u8,
    port: []u8,
    pathname: []u8,
    search: []u8,
    hash: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ParsedUrl;
    fn origin(alloc: std.mem.Allocator): ![]u8;
    fn host(alloc: std.mem.Allocator): ![]u8;
    fn href(alloc: std.mem.Allocator): ![]u8;
    fn cleanUrl(alloc: std.mem.Allocator): ![]u8;
}

export fn isDefaultPort(scheme: &[]u8, port: &[]u8): bool;
export fn isAbsoluteUrl(url: &[]u8): bool;
export fn parseUrl(alloc: std.mem.Allocator, raw: &[]u8): !ParsedUrl;
export fn removeDotSegments(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn getCleanUrlString(alloc: std.mem.Allocator, url_str: &[]u8): ![]u8;
export fn getCleanUrl(alloc: std.mem.Allocator, url: &ParsedUrl): ![]u8;
export fn getAbsoluteUrl(alloc: std.mem.Allocator, path: &[]u8, base_url: (&[]u8)?): ![]u8;
export fn normalizePath(alloc: std.mem.Allocator, path: &[]u8, base_url: (&[]u8)?): ![]u8;
export fn toPublicUrl(alloc: std.mem.Allocator, url_str: &[]u8, base_url: (&[]u8)?): ![]u8;
export fn stripSocketIoPrefix(alloc: std.mem.Allocator, pathname: &[]u8): ![]u8;
export fn resolveWebSocketUrl(alloc: std.mem.Allocator, path: &[]u8, base_url: (&[]u8)?): ![]u8;
export fn percentDecode(alloc: std.mem.Allocator, input: &[]u8, plus_as_space: bool): ![]u8;
export fn percentEncode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export class QueryParams {
    entries: std.ArrayListUnmanaged(StringPair),
    fn init(): QueryParams;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parse(alloc: std.mem.Allocator, search: &[]u8): !QueryParams;
    fn get(key: &[]u8): (&[]u8)?;
    fn has(key: &[]u8): bool;
    fn append(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn count(): usize;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
}

export enum PathSegmentKind {
    Literal,
    Param,
    OptionalParam,
    OneOrMoreParam,
    ZeroOrMoreParam,
    Wildcard,
    Splat
}

export class PathSegment {
    kind: PathSegmentKind,
    text: []u8,
    prefix: []u8,
    suffix: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompiledPathPattern {
    has_origin: bool,
    origin_pattern: []u8,
    match_any_origin: bool,
    match_all: bool,
    segments: std.ArrayListUnmanaged(PathSegment),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn compile(alloc: std.mem.Allocator, pattern: &[]u8): !CompiledPathPattern;
    fn match(alloc: std.mem.Allocator, clean_url: &[]u8): !MatchResult;
}

export fn wildcardMatch(text: &[]u8, pattern: &[]u8): bool;
export class SimpleRegex {
    pattern: []u8,
    ignore_case: bool,
    fn compile(alloc: std.mem.Allocator, pattern: &[]u8, ignore_case: bool): !SimpleRegex;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn testMatch(text: &[]u8): bool;
    fn execParams(alloc: std.mem.Allocator, text: &[]u8): !MatchResult;
}

export fn matchRequestUrl(alloc: std.mem.Allocator, url_str: &[]u8, pattern: &[]u8, base_url: (&[]u8)?): !MatchResult;
export fn matchRequestUrlRegex(alloc: std.mem.Allocator, url_str: &[]u8, regex: &SimpleRegex): !MatchResult;
export fn isCommonAssetRequest(alloc: std.mem.Allocator, request: &MswRequest): bool;
export fn normalizeAndDecorateResponse(alloc: std.mem.Allocator, body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
export class HttpResponse {
    fn create(alloc: std.mem.Allocator, body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn errorResponse(alloc: std.mem.Allocator): !MswResponse;
    fn text(alloc: std.mem.Allocator, body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn json(alloc: std.mem.Allocator, json_body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn jsonObject(alloc: std.mem.Allocator, fields: &[]StringPair, init_opt: HttpResponseInit?): !MswResponse;
    fn xml(alloc: std.mem.Allocator, body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn html(alloc: std.mem.Allocator, body: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn arrayBuffer(alloc: std.mem.Allocator, bytes: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
    fn formData(alloc: std.mem.Allocator, fields: &[]MultipartField, init_opt: HttpResponseInit?): !MswResponse;
    fn redirect(alloc: std.mem.Allocator, location: &[]u8, status: u16): !MswResponse;
}

export fn serializeMultipartFormData(alloc: std.mem.Allocator, fields: &[]MultipartField, boundary: &[]u8): ![]u8;
export class HttpResponseBuilder {
    status_code: u16,
    status_text: []u8,
    headers: MswHeaders,
    body: []u8,
    response_type: ResponseType,
    delay_ms: u64,
    fn init(): HttpResponseBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn status(_: auto, code: u16): &mut HttpResponseBuilder;
    fn statusText(_: auto, alloc: std.mem.Allocator, text_val: &[]u8): !&mut HttpResponseBuilder;
    fn header(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !&mut HttpResponseBuilder;
    fn appendHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !&mut HttpResponseBuilder;
    fn cookie(_: auto, alloc: std.mem.Allocator, c: MswCookie): !&mut HttpResponseBuilder;
    fn setCookieHeader(_: auto, alloc: std.mem.Allocator, raw_cookie: &[]u8): !&mut HttpResponseBuilder;
    fn delayMs(_: auto, ms: u64): &mut HttpResponseBuilder;
    fn textBody(_: auto, alloc: std.mem.Allocator, content: &[]u8): !&mut HttpResponseBuilder;
    fn jsonBody(_: auto, alloc: std.mem.Allocator, json_content: &[]u8): !&mut HttpResponseBuilder;
    fn rawBody(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !&mut HttpResponseBuilder;
    fn build(alloc: std.mem.Allocator): !MswResponse;
}

export fn computeRealisticDelayMs(seed: u64): u64;
export class DelayResolution {
    ms: u64,
    is_infinite: bool,
}

export fn resolveDelay(mode: DelayMode, seed: u64): DelayResolution;
export fn delay(mode: DelayMode, seed: u64): u64?;
export fn passthrough(alloc: std.mem.Allocator): !MswResponse;
export fn isPassthroughResponse(response: &MswResponse): bool;
export fn bypass(alloc: std.mem.Allocator, request: &MswRequest): !MswRequest;
export fn isBypassRequest(request: &MswRequest): bool;
export fn stripBypassHeader(alloc: std.mem.Allocator, request: &MswRequest): !MswRequest;
export fn serializeHttp1Response(alloc: std.mem.Allocator, response: &MswResponse): ![]u8;
export fn formatResponseBodyPreview(alloc: std.mem.Allocator, response: &MswResponse, max_len: usize): ![]u8;
export fn responseNoContent(alloc: std.mem.Allocator): !MswResponse;
export fn responseCreated(alloc: std.mem.Allocator, json_body: &[]u8, location: (&[]u8)?): !MswResponse;
export fn responseAccepted(alloc: std.mem.Allocator, json_body: &[]u8): !MswResponse;
export fn responseBadRequest(alloc: std.mem.Allocator, message: &[]u8): !MswResponse;
export fn responseUnauthorized(alloc: std.mem.Allocator, message: &[]u8): !MswResponse;
export fn responseForbidden(alloc: std.mem.Allocator, message: &[]u8): !MswResponse;
export fn responseNotFound(alloc: std.mem.Allocator, message: &[]u8): !MswResponse;
export fn responseInternalServerError(alloc: std.mem.Allocator, message: &[]u8): !MswResponse;
export fn responseCorsPreflight(alloc: std.mem.Allocator, allow_origin: &[]u8, allow_methods: &[]u8, allow_headers: &[]u8, max_age_secs: u64?): !MswResponse;
export class SerializedResponseInit {
    status: u16,
    status_text: []u8,
    headers: MswHeaders,
    body: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn toResponseInit(alloc: std.mem.Allocator, response: &MswResponse): !SerializedResponseInit;
export fn serializeHttp1Request(alloc: std.mem.Allocator, request: &MswRequest): ![]u8;
export fn parseHttp1Response(alloc: std.mem.Allocator, raw: &[]u8): !MswResponse;
export class ResponseBodyObserver {
    chunks: std.ArrayListUnmanaged([]u8),
    total_bytes: usize,
    is_closed: bool,
    is_errored: bool,
    fn init(): ResponseBodyObserver;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushChunk(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn finish(_: auto);
    fn fail(_: auto);
    fn chunkCount(): usize;
    fn collectBytes(alloc: std.mem.Allocator): ![]u8;
}

export fn serializeRequestToJson(alloc: std.mem.Allocator, request: &MswRequest): ![]u8;
export fn applyCorsHeaders(alloc: std.mem.Allocator, response: &mut MswResponse, origin: &[]u8, allow_credentials: bool): !void;
export fn applyCacheControl(alloc: std.mem.Allocator, response: &mut MswResponse, directive: &[]u8): !void;
export fn applyResponseCookie(alloc: std.mem.Allocator, response: &mut MswResponse, cookie: MswCookie): !void;
export fn applyDefaultSecurityHeaders(alloc: std.mem.Allocator, response: &mut MswResponse): !void;
export fn deserializeRequestFromJson(alloc: std.mem.Allocator, raw_json: &[]u8): !MswRequest;
export class JsonObjectBuilder {
    buf: std.ArrayListUnmanaged(u8),
    field_count: usize,
    closed: bool,
    fn init(alloc: std.mem.Allocator): !JsonObjectBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addString(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !&mut JsonObjectBuilder;
    fn addUint(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: u64): !&mut JsonObjectBuilder;
    fn addBool(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: bool): !&mut JsonObjectBuilder;
    fn addNull(_: auto, alloc: std.mem.Allocator, key: &[]u8): !&mut JsonObjectBuilder;
    fn addRaw(_: auto, alloc: std.mem.Allocator, key: &[]u8, raw_json: &[]u8): !&mut JsonObjectBuilder;
    fn finish(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn intoResponse(_: auto, alloc: std.mem.Allocator, init_opt: HttpResponseInit?): !MswResponse;
}

export class RequestHandlerOptions {
    once: bool,
}

export class ResponseResolutionContext {
    base_url: (&[]u8)?,
    quiet: bool,
    epoch_ms: u64,
}

export enum HttpMethodMatcherKind {
    Exact,
    All,
    Regex
}

export class HttpMethodMatcher {
    kind: HttpMethodMatcherKind,
    method: HttpMethods,
    regex: SimpleRegex?,
    fn exact(method: HttpMethods): HttpMethodMatcher;
    fn all(): HttpMethodMatcher;
    fn fromRegex(alloc: std.mem.Allocator, pattern: &[]u8, ignore_case: bool): !HttpMethodMatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpMethodMatcher;
    fn matches(actual_method: &[]u8): bool;
    fn displayStr(): &[]u8;
}

export class CustomPredicateResult {
    matches: bool,
    params: PathParams,
    fn matched(): CustomPredicateResult;
    fn matchedWithParams(params: PathParams): CustomPredicateResult;
    fn notMatched(): CustomPredicateResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpResolverInfo {
    request: &MswRequest,
    request_id: &[]u8,
    params: &PathParams,
    cookies: &CookieMap,
}

export class HttpRequestParsedResult {
    match: MatchResult,
    cookies: CookieMap,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpHandlerInfo {
    header: []u8,
    method_label: []u8,
    path_label: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpHandlerInfo;
}

export enum HttpPathPredicateKind {
    Pattern,
    Regex,
    CustomFn
}

export class HandlerExecutionResult {
    matched: bool,
    handler_header: []u8,
    response: MswResponse?,
    is_passthrough: bool,
    log_entry: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RequestHandlerBase {
    id: []u8,
    is_used: bool,
    once: bool,
    header: []u8,
    warning_message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !RequestHandlerBase;
    fn shouldSkip(): bool;
    fn markUsed(_: auto);
    fn restore(_: auto);
}

export class HttpHandler {
    base: RequestHandlerBase,
    info: HttpHandlerInfo,
    method_matcher: HttpMethodMatcher,
    predicate_kind: HttpPathPredicateKind,
    path_pattern: []u8,
    path_regex: SimpleRegex?,
    custom_predicate: HttpCustomPredicateFn?,
    resolver: HttpResponseResolverFn,
    fn init(alloc: std.mem.Allocator, method: HttpMethods, path_pattern: &[]u8, resolver: HttpResponseResolverFn, options: RequestHandlerOptions?): !HttpHandler;
    fn initRegex(alloc: std.mem.Allocator, method: HttpMethods, regex_pattern: &[]u8, ignore_case: bool, resolver: HttpResponseResolverFn, options: RequestHandlerOptions?): !HttpHandler;
    fn initCustom(alloc: std.mem.Allocator, method: HttpMethods, custom_pred: HttpCustomPredicateFn, resolver: HttpResponseResolverFn, options: RequestHandlerOptions?): !HttpHandler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpHandler;
    fn shouldSkip(): bool;
    fn restore(_: auto);
    fn hasRedundantQueryWarning(): bool;
    fn parse(alloc: std.mem.Allocator, request: &MswRequest, context: ResponseResolutionContext): !HttpRequestParsedResult;
    fn predicate(request: &MswRequest, parsed: &HttpRequestParsedResult): bool;
    fn testRequest(alloc: std.mem.Allocator, request: &MswRequest, context: ResponseResolutionContext): !bool;
    fn run(_: auto, alloc: std.mem.Allocator, request: &MswRequest, request_id: &[]u8, context: ResponseResolutionContext): !HandlerExecutionResult;
    fn formatLog(alloc: std.mem.Allocator, request: &MswRequest, response: &MswResponse, context: ResponseResolutionContext): ![]u8;
}

export class http {
    fn all(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn head(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn get(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn post(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn put(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn delete(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn patch(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn options(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn getRegex(alloc: std.mem.Allocator, regex_pattern: &[]u8, ignore_case: bool, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn postRegex(alloc: std.mem.Allocator, regex_pattern: &[]u8, ignore_case: bool, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
    fn custom(alloc: std.mem.Allocator, method: HttpMethods, pred: HttpCustomPredicateFn, resolver: HttpResponseResolverFn, opts: RequestHandlerOptions?): !HttpHandler;
}

export fn executeHttpHandlers(alloc: std.mem.Allocator, handlers: []HttpHandler, request: &MswRequest, request_id: &[]u8, context: ResponseResolutionContext): !HandlerExecutionResult;
export class SerializedRequestLog {
    method: []u8,
    url: []u8,
    headers_wire: []u8,
    body_preview: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn serializeRequestForLog(alloc: std.mem.Allocator, request: &MswRequest, max_body_len: usize): !SerializedRequestLog;
export class SerializedResponseLog {
    status: u16,
    status_text: []u8,
    headers_wire: []u8,
    body_preview: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn serializeResponseForLog(alloc: std.mem.Allocator, response: &MswResponse, max_body_len: usize): !SerializedResponseLog;
export fn countActiveHttpHandlers(handlers: &[]HttpHandler): usize;
export fn restoreAllHttpHandlers(handlers: []HttpHandler);
export fn findMatchingHttpHandlerIndex(alloc: std.mem.Allocator, handlers: &[]HttpHandler, request: &MswRequest, context: ResponseResolutionContext): !usize?;
export fn httpGetOnce(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn): !HttpHandler;
export fn httpPostOnce(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn): !HttpHandler;
export fn httpPutOnce(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn): !HttpHandler;
export fn httpDeleteOnce(alloc: std.mem.Allocator, path: &[]u8, resolver: HttpResponseResolverFn): !HttpHandler;
export enum GraphQLOperationType {
    Query,
    Mutation,
    Subscription,
    All
}

export enum GqlTokenKind {
    Name,
    LBrace,
    RBrace,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Colon,
    Equals,
    At,
    Dollar,
    Bang,
    Spread,
    StringLit,
    NumberLit,
    Eof
}

export class GqlToken {
    kind: GqlTokenKind,
    lexeme: &[]u8,
    offset: usize,
}

export class GqlLexer {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): GqlLexer;
    fn skipIgnored(_: auto);
    fn nextToken(_: auto): GqlToken;
}

export class ParsedGraphQLQuery {
    operation_type: GraphQLOperationType,
    operation_name: []u8,
    variable_names: std.ArrayListUnmanaged([]u8),
    root_fields: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isAnonymous(): bool;
}

export fn parseGraphQLQuery(alloc: std.mem.Allocator, query: &[]u8, explicit_op_name: (&[]u8)?): !ParsedGraphQLQuery;
export class ParsedGraphQLRequest {
    operation_type: GraphQLOperationType,
    operation_name: []u8,
    query: []u8,
    variables_json: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseGraphQLRequest(alloc: std.mem.Allocator, request: &MswRequest): !ParsedGraphQLRequest?;
export class GraphQLErrorItem {
    message: &[]u8,
    code: &[]u8,
    path: &[]u8,
}

export fn graphqlData(alloc: std.mem.Allocator, data_json: &[]u8, init_opt: HttpResponseInit?): !MswResponse;
export fn graphqlErrors(alloc: std.mem.Allocator, errors: &[]GraphQLErrorItem, init_opt: HttpResponseInit?): !MswResponse;
export class GraphQLResolverInfo {
    request: &MswRequest,
    request_id: &[]u8,
    query: &[]u8,
    operation_name: &[]u8,
    operation_type: GraphQLOperationType,
    variables_json: &[]u8,
    cookies: &CookieMap,
}

export enum GraphQLNameMatcherKind {
    Exact,
    Regex,
    Any
}

export class GraphQLHandler {
    base: RequestHandlerBase,
    operation_type: GraphQLOperationType,
    name_kind: GraphQLNameMatcherKind,
    operation_name: []u8,
    name_regex: SimpleRegex?,
    endpoint: []u8,
    resolver: GraphQLResponseResolverFn,
    fn init(alloc: std.mem.Allocator, op_type: GraphQLOperationType, op_name: &[]u8, endpoint: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn initRegex(alloc: std.mem.Allocator, op_type: GraphQLOperationType, name_regex_pattern: &[]u8, endpoint: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !GraphQLHandler;
    fn shouldSkip(): bool;
    fn restore(_: auto);
    fn run(_: auto, alloc: std.mem.Allocator, request: &MswRequest, request_id: &[]u8, context: ResponseResolutionContext): !HandlerExecutionResult;
}

export class GraphQLLink {
    endpoint: []u8,
    fn init(alloc: std.mem.Allocator, endpoint: &[]u8): !GraphQLLink;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn query(alloc: std.mem.Allocator, op_name: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn mutation(alloc: std.mem.Allocator, op_name: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn operation(alloc: std.mem.Allocator, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
}

export enum GraphQLSubscriptionMessageType {
    ConnectionInit,
    ConnectionAck,
    Ping,
    Pong,
    Subscribe,
    Next,
    Error,
    Complete
}

export class GraphQLSubscriptionMessage {
    msg_type: GraphQLSubscriptionMessageType,
    id: []u8,
    payload_json: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn serialize(alloc: std.mem.Allocator): ![]u8;
    fn parse(alloc: std.mem.Allocator, raw_json: &[]u8): !GraphQLSubscriptionMessage;
}

export class graphql {
    fn query(alloc: std.mem.Allocator, op_name: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn mutation(alloc: std.mem.Allocator, op_name: &[]u8, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn operation(alloc: std.mem.Allocator, resolver: GraphQLResponseResolverFn, options: RequestHandlerOptions?): !GraphQLHandler;
    fn link(alloc: std.mem.Allocator, endpoint: &[]u8): !GraphQLLink;
}

export class ActiveGraphQLSubscription {
    id: []u8,
    operation_name: []u8,
    query: []u8,
    variables_json: []u8,
    completed: bool,
    emitted_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GraphQLSubscriptionSession {
    acknowledged: bool,
    subscriptions: std.ArrayListUnmanaged(ActiveGraphQLSubscription),
    outbound_frames: std.ArrayListUnmanaged([]u8),
    fn init(): GraphQLSubscriptionSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn activeCount(): usize;
    fn outboundCount(): usize;
    fn handleClientFrame(_: auto, alloc: std.mem.Allocator, raw_json: &[]u8): !GraphQLSubscriptionMessageType;
    fn emitNext(_: auto, alloc: std.mem.Allocator, sub_id: &[]u8, data_json: &[]u8): !void;
    fn emitComplete(_: auto, alloc: std.mem.Allocator, sub_id: &[]u8): !void;
    fn broadcastToOperation(_: auto, alloc: std.mem.Allocator, operation_name: &[]u8, data_json: &[]u8): !usize;
}

export enum WebSocketDataKind {
    Text,
    Binary
}

export class WebSocketData {
    kind: WebSocketDataKind,
    payload: []u8,
    fn text(alloc: std.mem.Allocator, content: &[]u8): !WebSocketData;
    fn binary(alloc: std.mem.Allocator, bytes: &[]u8): !WebSocketData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !WebSocketData;
    fn len(): usize;
    fn isText(): bool;
    fn isBinary(): bool;
    fn asText(): &[]u8;
    fn asBytes(): &[]u8;
}

export enum WebSocketReadyState {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3
}

export enum WebSocketDirection {
    Incoming,
    Outgoing
}

export class WebSocketCloseEvent {
    code: u16,
    reason: []u8,
    was_clean: bool,
    fn init(alloc: std.mem.Allocator, code: u16, reason: &[]u8): !WebSocketCloseEvent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !WebSocketCloseEvent;
}

export fn isValidWebSocketCloseCode(code: u16): bool;
export class WebSocketMessageEvent {
    data: WebSocketData,
    origin: []u8,
    direction: WebSocketDirection,
    timestamp_ms: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !WebSocketMessageEvent;
}

export fn getMessageLength(data: &WebSocketData): usize;
export fn truncateMessage(alloc: std.mem.Allocator, message: &[]u8, max_len: usize): ![]u8;
export fn getPublicData(alloc: std.mem.Allocator, data: &WebSocketData): ![]u8;
export fn formatWebSocketLog(alloc: std.mem.Allocator, direction: WebSocketDirection, url: &[]u8, data: &WebSocketData, epoch_ms: u64): ![]u8;
export class WebSocketClientHandle {
    id: []u8,
    url: []u8,
    protocol: []u8,
    ready_state: WebSocketReadyState,
    sent_to_client: std.ArrayListUnmanaged(WebSocketData),
    received_from_client: std.ArrayListUnmanaged(WebSocketData),
    close_event: WebSocketCloseEvent?,
    fn init(alloc: std.mem.Allocator, id: &[]u8, url: &[]u8, protocol: &[]u8): !WebSocketClientHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOpen(): bool;
    fn isClosed(): bool;
    fn send(_: auto, alloc: std.mem.Allocator, text_msg: &[]u8): !void;
    fn sendBinary(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !void;
    fn sendData(_: auto, alloc: std.mem.Allocator, data: &WebSocketData): !void;
    fn receiveFromClient(_: auto, alloc: std.mem.Allocator, data: &WebSocketData): !void;
    fn close(_: auto, alloc: std.mem.Allocator, code: u16, reason: &[]u8): !void;
    fn sentCount(): usize;
    fn receivedCount(): usize;
    fn lastSentText(): (&[]u8)?;
    fn lastReceivedText(): (&[]u8)?;
}

export class WebSocketServerHandle {
    url: []u8,
    connected: bool,
    sent_to_server: std.ArrayListUnmanaged(WebSocketData),
    fn init(alloc: std.mem.Allocator, url: &[]u8): !WebSocketServerHandle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn connect(_: auto);
    fn close(_: auto);
    fn send(_: auto, alloc: std.mem.Allocator, text_msg: &[]u8): !void;
    fn sendBinary(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !void;
}

export class WebSocketClientStore {
    clients: std.ArrayListUnmanaged(WebSocketClientHandle),
    fn init(): WebSocketClientStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, client: WebSocketClientHandle): !void;
    fn has(client_id: &[]u8): bool;
    fn getMut(_: auto, client_id: &[]u8): (&mut WebSocketClientHandle)?;
    fn get(_: auto, client_id: &[]u8): (&WebSocketClientHandle)?;
    fn delete(_: auto, alloc: std.mem.Allocator, client_id: &[]u8): bool;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn count(): usize;
}

export class WebSocketClientManager {
    store: WebSocketClientStore,
    fn init(): WebSocketClientManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addClient(_: auto, alloc: std.mem.Allocator, client: WebSocketClientHandle): !void;
    fn removeClient(_: auto, alloc: std.mem.Allocator, client_id: &[]u8): bool;
    fn getClient(_: auto, client_id: &[]u8): (&mut WebSocketClientHandle)?;
    fn count(): usize;
    fn activeCount(): usize;
    fn broadcast(_: auto, alloc: std.mem.Allocator, text_msg: &[]u8): !usize;
    fn broadcastBinary(_: auto, alloc: std.mem.Allocator, bytes: &[]u8): !usize;
    fn broadcastExcept(_: auto, alloc: std.mem.Allocator, excluded_client_id: &[]u8, text_msg: &[]u8): !usize;
    fn closeAll(_: auto, alloc: std.mem.Allocator, code: u16, reason: &[]u8): !void;
}

export class WebSocketConnection {
    client: &mut WebSocketClientHandle,
    server: &mut WebSocketServerHandle,
    params: &PathParams,
    url: &[]u8,
    propagation_stopped: bool,
    fn stopPropagation(_: auto);
}

export class WebSocketHandler {
    id: []u8,
    url_pattern: []u8,
    is_regex: bool,
    url_regex: SimpleRegex?,
    clients: WebSocketClientManager,
    connect_listeners: std.ArrayListUnmanaged(WebSocketConnectFn),
    message_listeners: std.ArrayListUnmanaged(WebSocketMessageFn),
    close_listeners: std.ArrayListUnmanaged(WebSocketCloseFn),
    logs: std.ArrayListUnmanaged([]u8),
    quiet: bool,
    fn init(alloc: std.mem.Allocator, url_pattern: &[]u8): !WebSocketHandler;
    fn initRegex(alloc: std.mem.Allocator, regex_pattern: &[]u8, ignore_case: bool): !WebSocketHandler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn onConnection(_: auto, alloc: std.mem.Allocator, cb: WebSocketConnectFn): !void;
    fn onMessage(_: auto, alloc: std.mem.Allocator, cb: WebSocketMessageFn): !void;
    fn onClose(_: auto, alloc: std.mem.Allocator, cb: WebSocketCloseFn): !void;
    fn matchUrl(alloc: std.mem.Allocator, client_url: &[]u8, base_url: (&[]u8)?): !MatchResult;
    fn dispatchConnect(_: auto, alloc: std.mem.Allocator, client_url: &[]u8, protocol: &[]u8, base_url: (&[]u8)?): !([]u8)?;
    fn dispatchClientMessage(_: auto, alloc: std.mem.Allocator, client_id: &[]u8, data: &WebSocketData, epoch_ms: u64): !void;
    fn dispatchClose(_: auto, alloc: std.mem.Allocator, client_id: &[]u8, code: u16, reason: &[]u8): !void;
    fn broadcast(_: auto, alloc: std.mem.Allocator, text_msg: &[]u8): !usize;
    fn broadcastExcept(_: auto, alloc: std.mem.Allocator, excluded_client_id: &[]u8, text_msg: &[]u8): !usize;
}

export fn isWebSocketUpgradeRequest(request: &MswRequest): bool;
export class ws {
    fn link(alloc: std.mem.Allocator, url: &[]u8): !WebSocketHandler;
    fn linkRegex(alloc: std.mem.Allocator, pattern: &[]u8, ignore_case: bool): !WebSocketHandler;
}

export class WebSocketRoom {
    name: []u8,
    client_ids: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasClient(client_id: &[]u8): bool;
    fn addClient(_: auto, alloc: std.mem.Allocator, client_id: &[]u8): !void;
    fn removeClient(_: auto, alloc: std.mem.Allocator, client_id: &[]u8): bool;
}

export class WebSocketRoomManager {
    rooms: std.ArrayListUnmanaged(WebSocketRoom),
    fn init(): WebSocketRoomManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn join(_: auto, alloc: std.mem.Allocator, room_name: &[]u8, client_id: &[]u8): !void;
    fn leave(_: auto, alloc: std.mem.Allocator, room_name: &[]u8, client_id: &[]u8): bool;
    fn leaveAll(_: auto, alloc: std.mem.Allocator, client_id: &[]u8);
    fn memberCount(room_name: &[]u8): usize;
    fn broadcastToRoom(alloc: std.mem.Allocator, manager: &mut WebSocketClientManager, room_name: &[]u8, text_msg: &[]u8): !usize;
}

export fn parseWebSocketProtocols(alloc: std.mem.Allocator, header_val: &[]u8): ![][]u8;
export fn negotiateWebSocketSubprotocol(requested: &[]&[]u8, supported: &[]&[]u8): (&[]u8)?;
export fn buildWebSocketUpgradeResponse(alloc: std.mem.Allocator, accept_key: &[]u8, selected_protocol: (&[]u8)?): !MswResponse;
export class SseEventMessage {
    id: (&[]u8)?,
    event: (&[]u8)?,
    data: (&[]u8)?,
    retry: u64?,
    comment: (&[]u8)?,
    fn withData(data: &[]u8): SseEventMessage;
    fn withEvent(event: &[]u8, data: &[]u8): SseEventMessage;
    fn withRetry(retry_ms: u64): SseEventMessage;
    fn withComment(comment: &[]u8): SseEventMessage;
}

export class SseParsedEvent {
    event: []u8,
    data: []u8,
    id: []u8,
    retry: u64?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SseParsedEvent;
    fn eventType(): &[]u8;
}

export fn formatSseMessage(alloc: std.mem.Allocator, msg: SseEventMessage): ![]u8;
export class SseStreamParser {
    line_buf: std.ArrayListUnmanaged(u8),
    data_buf: std.ArrayListUnmanaged(u8),
    has_data: bool,
    cur_event: []u8,
    last_event_id: []u8,
    cur_retry: u64?,
    bom_checked: bool,
    events: std.ArrayListUnmanaged(SseParsedEvent),
    fn init(): SseStreamParser;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feed(_: auto, alloc: std.mem.Allocator, chunk: &[]u8): !void;
    fn flush(_: auto, alloc: std.mem.Allocator): !void;
    fn processLine(_: auto, alloc: std.mem.Allocator, line: &[]u8): !void;
    fn dispatchEvent(_: auto, alloc: std.mem.Allocator): !void;
    fn eventCount(): usize;
}

export fn parseSseStream(alloc: std.mem.Allocator, raw: &[]u8): ![]SseParsedEvent;
export enum SseClientState {
    Open,
    Closed,
    Errored
}

export class SseClient {
    id: []u8,
    state: SseClientState,
    last_event_id: []u8,
    retry_ms: u64?,
    raw_stream: std.ArrayListUnmanaged(u8),
    emitted_count: usize,
    fn init(alloc: std.mem.Allocator, id: &[]u8): !SseClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOpen(): bool;
    fn send(_: auto, alloc: std.mem.Allocator, msg: SseEventMessage): !void;
    fn sendData(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn sendEvent(_: auto, alloc: std.mem.Allocator, event: &[]u8, data: &[]u8): !void;
    fn sendRetry(_: auto, alloc: std.mem.Allocator, retry_ms: u64): !void;
    fn sendComment(_: auto, alloc: std.mem.Allocator, comment: &[]u8): !void;
    fn fail(_: auto);
    fn close(_: auto);
    fn toResponse(alloc: std.mem.Allocator): !MswResponse;
}

export class SseServer {
    url: []u8,
    connected: bool,
    fn init(alloc: std.mem.Allocator, url: &[]u8): !SseServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn connect(_: auto);
    fn close(_: auto);
}

export class SseResolverInfo {
    request: &MswRequest,
    request_id: &[]u8,
    params: &PathParams,
    cookies: &CookieMap,
    client: &mut SseClient,
    server: &mut SseServer,
}

export class SseHandler {
    base: RequestHandlerBase,
    path_pattern: []u8,
    is_regex: bool,
    path_regex: SimpleRegex?,
    resolver: SseResolverFn,
    fn init(alloc: std.mem.Allocator, path_pattern: &[]u8, resolver: SseResolverFn, opts: RequestHandlerOptions?): !SseHandler;
    fn initRegex(alloc: std.mem.Allocator, regex_pattern: &[]u8, ignore_case: bool, resolver: SseResolverFn, opts: RequestHandlerOptions?): !SseHandler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SseHandler;
    fn shouldSkip(): bool;
    fn restore(_: auto);
    fn run(_: auto, alloc: std.mem.Allocator, request: &MswRequest, request_id: &[]u8, context: ResponseResolutionContext): !HandlerExecutionResult;
}

export fn sse(alloc: std.mem.Allocator, path: &[]u8, resolver: SseResolverFn, opts: RequestHandlerOptions?): !SseHandler;
export fn sseRegex(alloc: std.mem.Allocator, regex_pattern: &[]u8, ignore_case: bool, resolver: SseResolverFn, opts: RequestHandlerOptions?): !SseHandler;
export fn createSseRequest(alloc: std.mem.Allocator, url: &[]u8, last_event_id: (&[]u8)?): !MswRequest;
export class SseHistoryEntry {
    id: []u8,
    event: []u8,
    data: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SseReconnectTracker {
    retry_ms: u64,
    reconnect_attempts: usize,
    last_event_id: []u8,
    history: std.ArrayListUnmanaged(SseHistoryEntry),
    fn init(default_retry_ms: u64): SseReconnectTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordEvent(_: auto, alloc: std.mem.Allocator, id: &[]u8, event: &[]u8, data: &[]u8): !void;
    fn registerReconnect(_: auto, new_retry_ms: u64?): u64;
    fn replayAfter(alloc: std.mem.Allocator, last_id: &[]u8, client: &mut SseClient): !usize;
    fn historyCount(): usize;
}

export class SseEventChannel {
    clients: std.ArrayListUnmanaged(SseClient),
    fn init(): SseEventChannel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addClient(_: auto, alloc: std.mem.Allocator, client: SseClient): !void;
    fn activeCount(): usize;
    fn broadcast(_: auto, alloc: std.mem.Allocator, msg: SseEventMessage): !usize;
    fn broadcastEvent(_: auto, alloc: std.mem.Allocator, event: &[]u8, data: &[]u8): !usize;
    fn closeAll(_: auto);
}

export enum AnyHandlerKind {
    Http,
    GraphQL,
    Sse,
    WebSocket
}

export class AnyHandler {
    kind: AnyHandlerKind,
    http_handler: HttpHandler?,
    graphql_handler: GraphQLHandler?,
    sse_handler: SseHandler?,
    ws_handler: WebSocketHandler?,
    fn fromHttp(h: HttpHandler): AnyHandler;
    fn fromGraphQL(h: GraphQLHandler): AnyHandler;
    fn fromSse(h: SseHandler): AnyHandler;
    fn fromWebSocket(h: WebSocketHandler): AnyHandler;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !AnyHandler;
    fn header(): &[]u8;
    fn isUsed(): bool;
    fn isOnce(): bool;
    fn restore(_: auto);
    fn runHttp(_: auto, alloc: std.mem.Allocator, request: &MswRequest, request_id: &[]u8, context: ResponseResolutionContext): !HandlerExecutionResult;
}

export class HandlersController {
    initial_handlers: std.ArrayListUnmanaged(AnyHandler),
    current_handlers: std.ArrayListUnmanaged(AnyHandler),
    fn init(): HandlersController;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HandlersController;
    fn addInitial(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn prepend(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn prependSlice(_: auto, alloc: std.mem.Allocator, handlers: &[]AnyHandler): !void;
    fn reset(_: auto, alloc: std.mem.Allocator): !void;
    fn resetWith(_: auto, alloc: std.mem.Allocator, next_handlers: &[]AnyHandler): !void;
    fn restore(_: auto);
    fn listHeaders(alloc: std.mem.Allocator): ![][]u8;
    fn count(): usize;
    fn initialCount(): usize;
}

export class UnhandledRequestOutcome {
    should_error: bool,
    warning_message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn evaluateUnhandledRequest(alloc: std.mem.Allocator, request: &MswRequest, strategy: UnhandledRequestStrategy, custom_cb: UnhandledRequestCallbackFn?, handler_count: usize): !UnhandledRequestOutcome;
export class SetupServerOptions {
    on_unhandled_request: UnhandledRequestStrategy,
    custom_unhandled_cb: UnhandledRequestCallbackFn?,
    base_url: (&[]u8)?,
    quiet: bool,
}

export class ServerHandleResult {
    request_id: []u8,
    matched: bool,
    passthrough: bool,
    bypassed: bool,
    handler_header: []u8,
    response: MswResponse?,
    log_entry: []u8,
    warning_message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SetupServer {
    ready_state: NetworkReadyState,
    events: LifeCycleEvents,
    controller: HandlersController,
    boundary_stack: std.ArrayListUnmanaged(HandlersController),
    cookie_store: CookieStore,
    options: SetupServerOptions,
    logs: std.ArrayListUnmanaged([]u8),
    warnings: std.ArrayListUnmanaged([]u8),
    epoch_ms: u64,
    fn init(): SetupServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isListening(): bool;
    fn listen(_: auto, opts: SetupServerOptions?): !void;
    fn close(_: auto);
    fn activeController(_: auto): &mut HandlersController;
    fn addInitialHandler(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn use(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn useHttp(_: auto, alloc: std.mem.Allocator, handler: HttpHandler): !void;
    fn useGraphQL(_: auto, alloc: std.mem.Allocator, handler: GraphQLHandler): !void;
    fn useSse(_: auto, alloc: std.mem.Allocator, handler: SseHandler): !void;
    fn useWebSocket(_: auto, alloc: std.mem.Allocator, handler: WebSocketHandler): !void;
    fn resetHandlers(_: auto, alloc: std.mem.Allocator): !void;
    fn resetHandlersWith(_: auto, alloc: std.mem.Allocator, next_handlers: &[]AnyHandler): !void;
    fn restoreHandlers(_: auto);
    fn listHandlers(_: auto, alloc: std.mem.Allocator): ![][]u8;
    fn handlerCount(_: auto): usize;
    fn pushBoundary(_: auto, alloc: std.mem.Allocator): !void;
    fn popBoundary(_: auto, alloc: std.mem.Allocator): bool;
    fn boundaryDepth(): usize;
    fn clearLogs(_: auto, alloc: std.mem.Allocator);
    fn handleRequest(_: auto, alloc: std.mem.Allocator, request: &MswRequest): !ServerHandleResult;
    fn handleWebSocketConnect(_: auto, alloc: std.mem.Allocator, client_url: &[]u8, protocol: &[]u8): !([]u8)?;
}

export fn setupServer(alloc: std.mem.Allocator, initial_handlers: &[]AnyHandler): !SetupServer;
export fn getResponse(alloc: std.mem.Allocator, handlers: []AnyHandler, request: &MswRequest, context: ResponseResolutionContext?): !MswResponse?;
export class SetupWorkerOptions {
    service_worker_url: &[]u8,
    service_worker_scope: &[]u8,
    quiet: bool,
    on_unhandled_request: UnhandledRequestStrategy,
    wait_until_ready: bool,
    base_url: (&[]u8)?,
}

export fn getAbsoluteWorkerUrl(alloc: std.mem.Allocator, worker_url: &[]u8, base_url: &[]u8): ![]u8;
export fn validateWorkerScope(alloc: std.mem.Allocator, scope_url: &[]u8, page_url: &[]u8): !bool;
export fn shouldInvalidateWorker(current_integrity: (&[]u8)?, expected_integrity: &[]u8): bool;
export class SetupWorker {
    server: SetupServer,
    worker_options: SetupWorkerOptions,
    worker_integrity: []u8,
    fn init(): SetupWorker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn start(_: auto, opts: SetupWorkerOptions?): !void;
    fn stop(_: auto);
    fn isStarted(): bool;
    fn use(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn resetHandlers(_: auto, alloc: std.mem.Allocator): !void;
    fn restoreHandlers(_: auto);
    fn listHandlers(_: auto, alloc: std.mem.Allocator): ![][]u8;
    fn handleRequest(_: auto, alloc: std.mem.Allocator, request: &MswRequest): !ServerHandleResult;
}

export fn setupWorker(alloc: std.mem.Allocator, initial_handlers: &[]AnyHandler): !SetupWorker;
export class HttpNetworkFrame {
    request_id: []u8,
    request: MswRequest,
    response: MswResponse?,
    is_handled: bool,
    is_bypassed: bool,
    fn init(alloc: std.mem.Allocator, request_id: &[]u8, request: &MswRequest): !HttpNetworkFrame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn respondWith(_: auto, alloc: std.mem.Allocator, res: MswResponse);
    fn markBypassed(_: auto);
}

export class WebSocketNetworkFrame {
    connection_id: []u8,
    url: []u8,
    protocol: []u8,
    is_handled: bool,
    fn init(alloc: std.mem.Allocator, connection_id: &[]u8, url: &[]u8, protocol: &[]u8): !WebSocketNetworkFrame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum WorkerChannelMessageType {
    MockActivate,
    MockDeactivate,
    MockingEnabled,
    ClientClosed,
    IntegrityCheckRequest,
    IntegrityCheckResponse,
    KeepaliveRequest,
    KeepaliveResponse,
    Request,
    MockResponse,
    Passthrough,
    NetworkError
}

export class WorkerChannelMessage {
    msg_type: WorkerChannelMessageType,
    request_id: []u8,
    payload: []u8,
    fn init(alloc: std.mem.Allocator, msg_type: WorkerChannelMessageType, request_id: &[]u8, payload: &[]u8): !WorkerChannelMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn serializeJson(alloc: std.mem.Allocator): ![]u8;
}

export class RecordedExchange {
    request_id: []u8,
    method: []u8,
    url: []u8,
    matched: bool,
    passthrough: bool,
    bypassed: bool,
    status: u16,
    handler_header: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RequestRecorder {
    exchanges: std.ArrayListUnmanaged(RecordedExchange),
    fn init(): RequestRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, request: &MswRequest, result: &ServerHandleResult): !void;
    fn count(): usize;
    fn countMatched(): usize;
    fn countByMethod(method: &[]u8): usize;
    fn hasUrl(url: &[]u8): bool;
}

export class NetworkApi {
    server: SetupServer,
    recorder: RequestRecorder,
    record_traffic: bool,
    fn define(alloc: std.mem.Allocator, initial_handlers: &[]AnyHandler): !NetworkApi;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn configure(_: auto, opts: SetupServerOptions);
    fn enable(_: auto): !void;
    fn disable(_: auto);
    fn readyState(): NetworkReadyState;
    fn use(_: auto, alloc: std.mem.Allocator, handler: AnyHandler): !void;
    fn resetHandlers(_: auto, alloc: std.mem.Allocator): !void;
    fn restoreHandlers(_: auto);
    fn dispatchHttpFrame(_: auto, alloc: std.mem.Allocator, frame: &mut HttpNetworkFrame): !ServerHandleResult;
}

