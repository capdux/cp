// Type definitions for CP

export error H3Err { OutOfMemory, BadRequest, Unauthorized, Forbidden, NotFound, MethodNotAllowed, PayloadTooLarge, UnsupportedMediaType, InternalServerError, InvalidHeader, InvalidCookie, InvalidSession, InvalidUrl, InvalidJson, AppFrozen }

export class H3Error {
    status: u16,
    status_text: []u8,
    message: []u8,
    data: []u8,
    unhandled: bool,
    fatal: bool,
    cause_msg: []u8,
    fn init(allocator: std.mem.Allocator, status: u16, message: &[]u8): !H3Error;
    fn initDetailed(allocator: std.mem.Allocator, status: u16, status_text: &[]u8, message: &[]u8, data: &[]u8, fatal: bool, unhandled: bool): !H3Error;
    fn clone(allocator: std.mem.Allocator): !H3Error;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setData(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn setCause(_: auto, allocator: std.mem.Allocator, cause: &[]u8): !void;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
    fn toResponse(allocator: std.mem.Allocator): !ServerResponse;
}

export fn createError(allocator: std.mem.Allocator, status: u16, message: &[]u8): !H3Error;
export fn isError(err_opt: H3Error?): bool;
export fn sanitizeStatusCode(status_code: u16, default_code: u16): u16;
export fn sanitizeStatusMessage(allocator: std.mem.Allocator, message: &[]u8): ![]u8;
export fn appendJsonQuoted(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class KeyValuePair {
    key: []u8,
    value: []u8,
}

export class H3Event {
    req: ServerRequest,
    res: ServerResponse,
    url: FastURL,
    params: std.ArrayList(KeyValuePair),
    context: std.ArrayList(KeyValuePair),
    handled: bool,
    path_override: []u8,
    fn init(allocator: std.mem.Allocator, method: &[]u8, raw_url: &[]u8, body: &[]u8): !H3Event;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setParam(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn getParam(key: &[]u8): (&[]u8)?;
    fn setContext(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn getContext(key: &[]u8): (&[]u8)?;
    fn setPathOverride(_: auto, allocator: std.mem.Allocator, new_path: &[]u8): !void;
    fn clearPathOverride(_: auto, allocator: std.mem.Allocator);
    fn path(): &[]u8;
    fn setBody(_: auto, allocator: std.mem.Allocator, body: &[]u8): !void;
}

export fn getMethod(event: &H3Event): &[]u8;
export fn isMethod(event: &H3Event, expected: &[]u8, allow_head: bool): bool;
export fn assertMethod(event: &H3Event, expected: &[]u8, allow_head: bool): !void;
export fn getRequestPath(event: &H3Event): &[]u8;
export fn getRequestHeader(event: &H3Event, name: &[]u8): (&[]u8)?;
export fn getHeader(event: &H3Event, name: &[]u8): (&[]u8)?;
export fn getRequestHost(event: &H3Event, x_forwarded_host: bool): &[]u8;
export fn getRequestProtocol(event: &H3Event, x_forwarded_proto: bool): &[]u8;
export fn getRequestIP(event: &H3Event, x_forwarded_for: bool): (&[]u8)?;
export fn getRouterParam(event: &H3Event, name: &[]u8): (&[]u8)?;
export fn getQueryParam(event: &H3Event, name: &[]u8): (&[]u8)?;
export fn getResponseStatus(event: &H3Event): u16;
export fn getResponseStatusText(event: &H3Event): &[]u8;
export fn setResponseStatus(event: &mut H3Event, allocator: std.mem.Allocator, code: u16, text_opt: (&[]u8)?): !void;
export fn getResponseHeader(event: &H3Event, name: &[]u8): (&[]u8)?;
export fn setResponseHeader(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
export fn setHeader(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
export fn appendResponseHeader(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
export fn appendHeader(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
export fn removeResponseHeader(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8);
export fn clearResponseHeaders(event: &mut H3Event, allocator: std.mem.Allocator, names_opt: (&[]&[]u8)?);
export fn defaultContentType(event: &mut H3Event, allocator: std.mem.Allocator, content_type: &[]u8): !void;
export fn setServerTiming(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, dur_ms: f64?, desc: (&[]u8)?): !void;
export enum SameSite {
    None,
    Lax,
    Strict,
    Unset
}

export class CookieSerializeOptions {
    path: &[]u8,
    domain: &[]u8,
    max_age: i64?,
    expires: &[]u8,
    http_only: bool,
    secure: bool,
    partitioned: bool,
    same_site: SameSite,
}

export class CookiePair {
    name: []u8,
    value: []u8,
}

export fn parseCookieHeader(allocator: std.mem.Allocator, header: &[]u8): ![]CookiePair;
export fn freeCookiePairs(allocator: std.mem.Allocator, pairs: []CookiePair);
export fn parseCookies(allocator: std.mem.Allocator, event: &H3Event): ![]CookiePair;
export fn getCookie(allocator: std.mem.Allocator, event: &H3Event, name: &[]u8): !([]u8)?;
export fn serializeCookie(allocator: std.mem.Allocator, name: &[]u8, value: &[]u8, opts: CookieSerializeOptions): ![]u8;
export fn setCookie(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8, opts: CookieSerializeOptions): !void;
export fn deleteCookie(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, opts: CookieSerializeOptions): !void;
export fn setChunkedCookie(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8, chunk_size: usize, opts: CookieSerializeOptions): !void;
export fn getChunkedCookie(allocator: std.mem.Allocator, event: &H3Event, name: &[]u8): !([]u8)?;
export fn deleteChunkedCookie(event: &mut H3Event, allocator: std.mem.Allocator, name: &[]u8, max_chunks: usize, opts: CookieSerializeOptions): !void;
export class FormField {
    key: []u8,
    value: []u8,
}

export class MultipartPart {
    name: []u8,
    filename: []u8,
    content_type: []u8,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BasicAuthCredentials {
    username: []u8,
    password: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn readRawBody(allocator: std.mem.Allocator, event: &H3Event): !([]u8)?;
export fn readBody(allocator: std.mem.Allocator, event: &H3Event): !([]u8)?;
export fn assertBodySize(event: &H3Event, max_bytes: usize): !void;
export fn requireContentType(event: &H3Event, expected: &[]u8): !void;
export fn readFormDataBody(allocator: std.mem.Allocator, event: &H3Event): ![]FormField;
export fn parseUrlEncodedForm(allocator: std.mem.Allocator, raw: &[]u8): ![]FormField;
export fn freeFormFields(allocator: std.mem.Allocator, fields: []FormField);
export fn extractMultipartBoundary(content_type: &[]u8): (&[]u8)?;
export fn readMultipartFormData(allocator: std.mem.Allocator, event: &H3Event): ![]MultipartPart;
export fn parseMultipartFormData(allocator: std.mem.Allocator, body: &[]u8, boundary: &[]u8): ![]MultipartPart;
export fn freeMultipartParts(allocator: std.mem.Allocator, parts: []MultipartPart);
export fn parseBasicAuth(allocator: std.mem.Allocator, event: &H3Event): !BasicAuthCredentials?;
export fn requireBasicAuth(event: &mut H3Event, allocator: std.mem.Allocator, expected_user: &[]u8, expected_pass: &[]u8, realm: &[]u8): !bool;
export fn getRequestFingerprint(allocator: std.mem.Allocator, event: &H3Event, include_ip: bool, include_method: bool, include_path: bool, include_user_agent: bool): ![]u8;
export class EventStreamMessage {
    id: &[]u8,
    event_name: &[]u8,
    data: &[]u8,
    retry: u64?,
}

export class EventStream {
    buffer: std.ArrayList(u8),
    closed: bool,
    fn init(): EventStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, msg: EventStreamMessage): !void;
    fn pushText(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn pushComment(_: auto, allocator: std.mem.Allocator, comment: &[]u8): !void;
    fn close(_: auto);
    fn flushToEvent(_: auto, event: &mut H3Event, allocator: std.mem.Allocator): !void;
}

export fn createEventStream(event: &mut H3Event, allocator: std.mem.Allocator): !EventStream;
export fn sendNoContent(event: &mut H3Event, allocator: std.mem.Allocator, code: u16): !void;
export fn sendRedirect(event: &mut H3Event, allocator: std.mem.Allocator, location: &[]u8, code: u16): !void;
export fn sendHtml(event: &mut H3Event, allocator: std.mem.Allocator, html: &[]u8, status: u16): !void;
export fn sendJson(event: &mut H3Event, allocator: std.mem.Allocator, json_body: &[]u8, status: u16): !void;
export fn sendText(event: &mut H3Event, allocator: std.mem.Allocator, text_body: &[]u8, status: u16): !void;
export fn sendError(event: &mut H3Event, allocator: std.mem.Allocator, err_val: &H3Error): !void;
export fn sendWebResponse(event: &mut H3Event, allocator: std.mem.Allocator, resp: &ServerResponse): !void;
export fn sendIterable(event: &mut H3Event, allocator: std.mem.Allocator, chunks: &[]&[]u8): !void;
export fn mimeTypeForExt(ext: &[]u8): &[]u8;
export class StaticAssetMeta {
    content_type: &[]u8,
    etag: &[]u8,
    mtime: i64,
    size: usize,
    content: &[]u8,
}

export fn serveStaticAsset(event: &mut H3Event, allocator: std.mem.Allocator, asset: StaticAssetMeta): !bool;
export enum CorsOriginMode {
    Wildcard,
    Null,
    ExactList
}

export class H3CorsOptions {
    origin_mode: CorsOriginMode,
    allowed_origins: &[]&[]u8,
    methods: &[]&[]u8,
    allow_headers: &[]&[]u8,
    expose_headers: &[]&[]u8,
    credentials: bool,
    max_age: &[]u8,
    preflight_status: u16,
}

export fn isPreflightRequest(event: &H3Event): bool;
export fn isCorsOriginAllowed(origin: (&[]u8)?, opts: H3CorsOptions): bool;
export fn appendCorsOriginHeader(event: &mut H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void;
export fn appendCorsPreflightHeaders(event: &mut H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void;
export fn appendCorsActualHeaders(event: &mut H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void;
export fn handleCors(event: &mut H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !bool;
export class CacheControlDirectives {
    public_cache: bool,
    private_cache: bool,
    no_cache: bool,
    no_store: bool,
    must_revalidate: bool,
    immutable: bool,
    max_age: i64?,
    s_maxage: i64?,
    stale_while_revalidate: i64?,
    stale_if_error: i64?,
}

export fn parseCacheControl(header: &[]u8): CacheControlDirectives;
export fn formatCacheControl(allocator: std.mem.Allocator, dir: CacheControlDirectives): ![]u8;
export fn computeEtag(allocator: std.mem.Allocator, body: &[]u8, weak: bool): ![]u8;
export class CacheHeaderOptions {
    etag: &[]u8,
    modified_time: &[]u8,
    max_age: i64?,
    cache_controls: &[]u8,
}

export fn handleCacheHeaders(event: &mut H3Event, allocator: std.mem.Allocator, opts: CacheHeaderOptions): !bool;
export class CacheEntry {
    key: []u8,
    body: []u8,
    etag: []u8,
    content_type: []u8,
    status: u16,
    expires_at: i64,
    stale_until: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MemoryCacheStore {
    entries: std.ArrayList(CacheEntry),
    max_entries: usize,
    fn init(max_entries: usize): MemoryCacheStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, body: &[]u8, content_type: &[]u8, status: u16, now_sec: i64, max_age_sec: i64, swr_sec: i64): !void;
    fn get(key: &[]u8, now_sec: i64): (&CacheEntry)?;
    fn isFresh(entry: &CacheEntry, now_sec: i64): bool;
    fn invalidate(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
}

export class ProxyOptions {
    target: &[]u8,
    change_origin: bool,
    x_forwarded_headers: bool,
    strip_prefix: &[]u8,
    cookie_domain_rewrite: &[]u8,
    cookie_path_rewrite: &[]u8,
}

export fn isHopByHopHeader(name: &[]u8): bool;
export fn rewriteProxyPath(allocator: std.mem.Allocator, target_base: &[]u8, req_path: &[]u8, strip_prefix: &[]u8): ![]u8;
export fn mergeProxyHeaders(allocator: std.mem.Allocator, event: &H3Event, opts: ProxyOptions): !ServerHeaders;
export fn rewriteSetCookieAttr(allocator: std.mem.Allocator, set_cookie: &[]u8, attr_name: &[]u8, new_value: &[]u8): ![]u8;
export fn buildProxyRequest(allocator: std.mem.Allocator, event: &H3Event, opts: ProxyOptions): !ServerRequest;
export class SessionConfig {
    name: &[]u8,
    password: &[]u8,
    max_age: i64?,
    cookie_path: &[]u8,
    http_only: bool,
    secure: bool,
    same_site: SameSite,
}

export class SessionEntry {
    key: []u8,
    value: []u8,
}

export class Session {
    id: []u8,
    created_at: i64,
    data: std.ArrayList(SessionEntry),
    fn init(allocator: std.mem.Allocator, id: &[]u8, created_at: i64): !Session;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn serializePayload(allocator: std.mem.Allocator): ![]u8;
    fn deserializePayload(allocator: std.mem.Allocator, payload: &[]u8): !Session;
}

export fn sealSession(allocator: std.mem.Allocator, sess: &Session, password: &[]u8): ![]u8;
export fn unsealSession(allocator: std.mem.Allocator, token: &[]u8, password: &[]u8): !Session;
export fn getSession(allocator: std.mem.Allocator, event: &H3Event, config: SessionConfig): !Session;
export fn updateSession(event: &mut H3Event, allocator: std.mem.Allocator, config: SessionConfig, sess: &Session): !void;
export fn clearSession(event: &mut H3Event, allocator: std.mem.Allocator, config: SessionConfig): !void;
export class RouteParam {
    key: []u8,
    value: []u8,
}

export class RouteMatch {
    route_idx: usize,
    params: []RouteParam,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getParam(key: &[]u8): (&[]u8)?;
}

export class RoutePattern {
    method: []u8,
    pattern: []u8,
    handler_id: usize,
    active: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class H3Router {
    routes: std.ArrayList(RoutePattern),
    fn init(): H3Router;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRoute(_: auto, allocator: std.mem.Allocator, method: &[]u8, pattern: &[]u8, handler_id: usize): !usize;
    fn removeRoute(_: auto, method: &[]u8, pattern: &[]u8): bool;
    fn match(allocator: std.mem.Allocator, method: &[]u8, path: &[]u8): !RouteMatch?;
}

export fn normalizeRoutePath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn matchPattern(allocator: std.mem.Allocator, pattern: &[]u8, path: &[]u8): !([]RouteParam)?;
export class RouteRuleHeader {
    name: &[]u8,
    value: &[]u8,
}

export class RouteRule {
    pattern: &[]u8,
    redirect_to: &[]u8,
    redirect_status: u16,
    headers: &[]RouteRuleHeader,
    cors: bool,
    cache_max_age: i64?,
    proxy_to: &[]u8,
}

export class RouteRuleMatcher {
    rules: std.ArrayList(RouteRule),
    fn init(): RouteRuleMatcher;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRule(_: auto, allocator: std.mem.Allocator, rule: RouteRule): !void;
    fn matchAll(allocator: std.mem.Allocator, path: &[]u8): ![]RouteRule;
}

export class H3Config {
    debug: bool,
}

export class MountedBase {
    base: []u8,
    handler: H3HandlerFn,
}

export class TracingSpan {
    name: []u8,
    start_ns: i128,
    end_ns: i128,
    status_code: u16,
    fn start(allocator: std.mem.Allocator, name: &[]u8): !TracingSpan;
    fn end(_: auto, status: u16);
    fn durationMs(): f64;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class H3 {
    config: H3Config,
    router: H3Router,
    handlers: std.ArrayList(H3HandlerFn),
    middlewares: std.ArrayList(H3MiddlewareFn),
    mounted: std.ArrayList(MountedBase),
    rules: RouteRuleMatcher,
    on_error_hook: H3ErrorHookFn?,
    frozen: bool,
    fn init(config: H3Config): H3;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn freeze(_: auto);
    fn use(_: auto, allocator: std.mem.Allocator, mw: H3MiddlewareFn): !void;
    fn on(_: auto, allocator: std.mem.Allocator, method: &[]u8, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn get(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn post(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn put(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn delete(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn patch(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn all(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, handler: H3HandlerFn): !void;
    fn mount(_: auto, allocator: std.mem.Allocator, base: &[]u8, handler: H3HandlerFn): !void;
    fn addRule(_: auto, allocator: std.mem.Allocator, rule: RouteRule): !void;
    fn setOnError(_: auto, hook: H3ErrorHookFn);
    fn handle(allocator: std.mem.Allocator, event: &mut H3Event): !void;
    fn request(allocator: std.mem.Allocator, method: &[]u8, url: &[]u8, body: &[]u8): !H3Event;
}

export fn createApp(config: H3Config): H3;
export fn createRouter(config: H3Config): H3;
export fn freezeApp(app: &mut H3);
export class JsonRpcRequest {
    id: []u8,
    method: []u8,
    params_json: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatJsonRpcResult(allocator: std.mem.Allocator, id: &[]u8, result_json: &[]u8): ![]u8;
export fn formatJsonRpcError(allocator: std.mem.Allocator, id: &[]u8, code: i32, message: &[]u8): ![]u8;
export class AcceptCandidate {
    value: []u8,
    quality: f64,
    order: usize,
}

export fn freeAcceptCandidates(allocator: std.mem.Allocator, list: []AcceptCandidate);
export fn parseAcceptHeader(allocator: std.mem.Allocator, header: &[]u8): ![]AcceptCandidate;
export fn negotiateMediaType(allocator: std.mem.Allocator, accept_header: &[]u8, offered: &[]&[]u8): !(&[]u8)?;
export fn negotiateEncoding(allocator: std.mem.Allocator, accept_encoding: &[]u8, supported: &[]&[]u8): !(&[]u8)?;
export enum ResponsePayloadKind {
    Empty,
    Text,
    Html,
    Json,
    Binary,
    Error
}

export class NormalizedPayload {
    kind: ResponsePayloadKind,
    status: u16,
    body: []u8,
    content_type: []u8,
    fn initText(allocator: std.mem.Allocator, text: &[]u8): !NormalizedPayload;
    fn initHtml(allocator: std.mem.Allocator, html: &[]u8): !NormalizedPayload;
    fn initJson(allocator: std.mem.Allocator, json: &[]u8): !NormalizedPayload;
    fn initBinary(allocator: std.mem.Allocator, bytes: &[]u8, content_type: &[]u8): !NormalizedPayload;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn applyToEvent(event: &mut H3Event, allocator: std.mem.Allocator): !void;
}

export class H3Plugin {
    name: &[]u8,
    setup: H3PluginFn,
    fn install(app: &mut H3, allocator: std.mem.Allocator): !void;
}

export fn definePlugin(name: &[]u8, setup: H3PluginFn): H3Plugin;
export class BaseMountedHandler {
    base_path: []u8,
    handler: H3HandlerFn,
    fn init(allocator: std.mem.Allocator, base: &[]u8, handler: H3HandlerFn): !BaseMountedHandler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn dispatch(event: &mut H3Event, allocator: std.mem.Allocator): !bool;
}

export fn invokeWebHandler(app: &H3, allocator: std.mem.Allocator, req: &ServerRequest): !ServerResponse;
export fn normalizeMethod(allocator: std.mem.Allocator, method: &[]u8): ![]u8;
export fn isNullBodyStatus(status: u16): bool;
export fn appendAcceptQuery(allocator: std.mem.Allocator, url: &[]u8, accept: &[]u8): ![]u8;
export fn setResponseHeaders(event: &mut H3Event, allocator: std.mem.Allocator, pairs: &[][2]&[]u8): !void;
export fn appendResponseHeaders(event: &mut H3Event, allocator: std.mem.Allocator, pairs: &[][2]&[]u8): !void;
export class CacheRuleConfig {
    enabled: bool,
    max_age: i64,
    stale_max_age: i64,
    swr: bool,
    vary: &[]&[]u8,
}

export class ProxyRuleConfig {
    to: &[]u8,
    strip_prefix: &[]u8,
    change_origin: bool,
}

export class RedirectRuleConfig {
    to: &[]u8,
    status: u16,
    preserve_query: bool,
}

export class CompiledRouteRule {
    pattern: []u8,
    specificity: usize,
    redirect: RedirectRuleConfig?,
    proxy: ProxyRuleConfig?,
    cache: CacheRuleConfig?,
    cors: H3CorsOptions?,
    headers: std.ArrayList(RouteRuleHeader),
    index_robots: bool?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn ruleSpecificityScore(pattern: &[]u8): usize;
export class RouteRuleEngine {
    compiled: std.ArrayList(CompiledRouteRule),
    fn init(): RouteRuleEngine;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn compileAndAdd(_: auto, allocator: std.mem.Allocator, rule: RouteRule): !void;
    fn addCompiled(_: auto, allocator: std.mem.Allocator, rule: CompiledRouteRule): !void;
    fn sortBySpecificity(_: auto);
    fn apply(allocator: std.mem.Allocator, event: &mut H3Event): !bool;
}

export fn formatCacheRuleHeader(allocator: std.mem.Allocator, cfg: CacheRuleConfig): ![]u8;
export fn resolveRedirectLocation(allocator: std.mem.Allocator, redir: RedirectRuleConfig, search: &[]u8): ![]u8;
export fn isWebSocketUpgrade(event: &H3Event): bool;
export fn computeWebSocketAccept(allocator: std.mem.Allocator, client_key: &[]u8): ![]u8;
export fn applyWebSocketUpgradeHeaders(event: &mut H3Event, allocator: std.mem.Allocator, subprotocol: (&[]u8)?): !bool;
export class WebSocketPeer {
    id: []u8,
    url: []u8,
    topics: std.ArrayList([]u8),
    closed: bool,
    fn init(allocator: std.mem.Allocator, id: &[]u8, url: &[]u8): !WebSocketPeer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, topic: &[]u8): !void;
    fn unsubscribe(_: auto, allocator: std.mem.Allocator, topic: &[]u8): bool;
    fn isSubscribed(topic: &[]u8): bool;
    fn close(_: auto);
}

export class JsonRpcMethodEntry {
    name: []u8,
    handler: JsonRpcMethodFn,
}

export class JsonRpcDispatcher {
    methods: std.ArrayList(JsonRpcMethodEntry),
    fn init(): JsonRpcDispatcher;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, name: &[]u8, handler: JsonRpcMethodFn): !void;
    fn dispatch(allocator: std.mem.Allocator, raw_json: &[]u8): ![]u8;
    fn handleEvent(allocator: std.mem.Allocator, event: &mut H3Event): !void;
}

export fn withLeadingSlash(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn withoutLeadingSlash(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn withTrailingSlash(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn withoutTrailingSlash(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn cleanDoubleSlashes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn joinUrlPath(allocator: std.mem.Allocator, base: &[]u8, sub: &[]u8): ![]u8;
export class TraceContext {
    version: []u8,
    trace_id: []u8,
    parent_id: []u8,
    trace_flags: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isSampled(): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn parseTraceparent(allocator: std.mem.Allocator, header: &[]u8): !TraceContext?;
export class SecurityHeadersConfig {
    x_content_type_options: &[]u8,
    x_frame_options: &[]u8,
    referrer_policy: &[]u8,
    strict_transport_security: &[]u8,
    content_security_policy: &[]u8,
}

export fn applySecurityHeaders(event: &mut H3Event, allocator: std.mem.Allocator, cfg: SecurityHeadersConfig): !void;
export class RateLimitBucket {
    key: []u8,
    count: usize,
    window_start: i64,
}

export class RateLimiter {
    max_requests: usize,
    window_sec: i64,
    buckets: std.ArrayList(RateLimitBucket),
    fn init(max_requests: usize, window_sec: i64): RateLimiter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn check(_: auto, allocator: std.mem.Allocator, key: &[]u8, now_sec: i64): !usize?;
    fn applyToEvent(_: auto, allocator: std.mem.Allocator, event: &mut H3Event, now_sec: i64): !bool;
}

export class CliServeOptions {
    entry: &[]u8,
    host: &[]u8,
    port: u16,
    prod: bool,
}

export fn parseCliServeArgs(args: &[]&[]u8): CliServeOptions;
export class ServeAdapterOptions {
    runtime: RuntimeKind,
    hostname: &[]u8,
    port: u16,
    reuse_port: bool,
    silent: bool,
    trust_proxy: bool,
}

export class RuntimeAdapter {
    runtime: RuntimeKind,
    app: &H3,
    options: ServeAdapterOptions,
    fn forNode(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn forBun(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn forDeno(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn forCloudflare(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn forServiceWorker(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn forGeneric(app: &H3, opts: ServeAdapterOptions): RuntimeAdapter;
    fn name(): &[]u8;
    fn fetch(allocator: std.mem.Allocator, req: &ServerRequest): !ServerResponse;
    fn formatListenUrl(allocator: std.mem.Allocator): ![]u8;
}

export class ByteRange {
    start: usize,
    end: usize,
    valid: bool,
}

export fn parseByteRange(header: &[]u8, total_size: usize): ByteRange;
export fn sanitizeStaticPath(allocator: std.mem.Allocator, raw_path: &[]u8): !([]u8)?;
export class StaticEntry {
    path: []u8,
    content_type: []u8,
    etag: []u8,
    body: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StaticAssetRouter {
    entries: std.ArrayList(StaticEntry),
    index_file: &[]u8,
    cache_control: &[]u8,
    fn init(): StaticAssetRouter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, path: &[]u8, body: &[]u8, content_type_opt: (&[]u8)?): !void;
    fn find(path: &[]u8): (&StaticEntry)?;
    fn serve(allocator: std.mem.Allocator, event: &mut H3Event): !bool;
}

export class CachedHandlerOptions {
    name: &[]u8,
    group: &[]u8,
    max_age: i64,
    stale_max_age: i64,
    swr: bool,
    varies: &[]&[]u8,
    should_bypass_cookies: bool,
}

export enum CacheLookupStatus {
    Miss,
    HitFresh,
    HitStale,
    Bypass
}

export class CacheExecutionResult {
    status: CacheLookupStatus,
    key: []u8,
    etag: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildCacheKey(allocator: std.mem.Allocator, event: &H3Event, opts: CachedHandlerOptions): ![]u8;
export fn shouldBypassCache(event: &H3Event, opts: CachedHandlerOptions): bool;
export class CachedEventHandler {
    store: &mut MemoryCacheStore,
    handler: H3HandlerFn,
    options: CachedHandlerOptions,
    fn init(store: &mut MemoryCacheStore, handler: H3HandlerFn, options: CachedHandlerOptions): CachedEventHandler;
    fn execute(allocator: std.mem.Allocator, event: &mut H3Event, now_sec: i64): !CacheExecutionResult;
}

export fn mergeVaryHeader(allocator: std.mem.Allocator, existing: &[]u8, additions: &[]&[]u8): ![]u8;
export class EventStreamSubscriber {
    id: []u8,
    topic: []u8,
    stream: EventStream,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EventStreamHub {
    subscribers: std.ArrayList(EventStreamSubscriber),
    fn init(): EventStreamHub;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, id: &[]u8, topic: &[]u8): !usize;
    fn unsubscribe(_: auto, allocator: std.mem.Allocator, id: &[]u8): bool;
    fn broadcast(_: auto, allocator: std.mem.Allocator, topic: &[]u8, msg: EventStreamMessage): !usize;
    fn subscriberCount(topic: &[]u8): usize;
}

export fn formatContentDisposition(allocator: std.mem.Allocator, disposition: &[]u8, filename: (&[]u8)?): ![]u8;
export fn formatLinkHeader(allocator: std.mem.Allocator, url: &[]u8, rel: &[]u8, as_type: (&[]u8)?): ![]u8;
export fn setAttachmentHeader(event: &mut H3Event, allocator: std.mem.Allocator, filename: &[]u8): !void;
export fn appendLinkHeader(event: &mut H3Event, allocator: std.mem.Allocator, url: &[]u8, rel: &[]u8, as_type: (&[]u8)?): !void;
export class CookieJar {
    cookies: std.ArrayList(CookiePair),
    fn init(): CookieJar;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn captureFromEvent(_: auto, allocator: std.mem.Allocator, event: &H3Event): !void;
    fn formatCookieHeader(allocator: std.mem.Allocator): ![]u8;
}

