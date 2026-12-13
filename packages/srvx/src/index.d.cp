// Type definitions for CP

export error SrvxError { InvalidUrl, BodyTooLarge, InvalidRange, RangeNotSatisfiable, PathTraversal, UnauthorizedClientCert, ForbiddenClientCert, ServerClosed, ServerDraining, EntryNotFound, InvalidCliArgument, HandlerFailed, OutOfMemory }

export enum RuntimeKind {
    Generic,
    Node,
    Bun,
    Deno,
    Cloudflare,
    Bunny,
    ServiceWorker,
    AwsLambda
}

export fn runtimeName(rt: RuntimeKind): &[]u8;
export class HeaderPair {
    name: &[]u8,
    value: &[]u8,
}

export class ServerHeaders {
    entries: std.ArrayList(HeaderPair),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn append(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn getAll(allocator: std.mem.Allocator, name: &[]u8): ![]&[]u8;
    fn has(name: &[]u8): bool;
    fn delete(_: auto, allocator: std.mem.Allocator, name: &[]u8): bool;
    fn clone(allocator: std.mem.Allocator): !ServerHeaders;
    fn len(): usize;
}

export enum TrustProxyMode {
    Disabled,
    All,
    Loopback,
    AllowList
}

export class TrustProxyConfig {
    mode: TrustProxyMode,
    allow_list: &[]&[]u8,
}

export class TlsOptions {
    cert: &[]u8,
    key: &[]u8,
    ca: &[]u8,
    passphrase: &[]u8,
    request_cert: bool,
    reject_unauthorized: bool,
}

export class ServerRequestTLS {
    authorized: bool,
    authorization_error: (&[]u8)?,
    subject_cn: &[]u8,
    issuer_cn: &[]u8,
    fingerprint256: &[]u8,
    serial_number: &[]u8,
    cipher_name: &[]u8,
    protocol_version: &[]u8,
}

export class ServerRequest {
    method: &[]u8,
    url: &[]u8,
    owns_url: bool,
    headers: ServerHeaders,
    body: &[]u8,
    owns_body: bool,
    ip: (&[]u8)?,
    owns_ip: bool,
    protocol: &[]u8,
    host: &[]u8,
    runtime: RuntimeKind,
    tls: ServerRequestTLS?,
    wait_until_count: usize,
    fn init(allocator: std.mem.Allocator, method: &[]u8, url: &[]u8): !ServerRequest;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setBody(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn setUrl(_: auto, allocator: std.mem.Allocator, new_url: &[]u8): !void;
    fn setIp(_: auto, allocator: std.mem.Allocator, new_ip: &[]u8): !void;
    fn waitUntil(_: auto);
}

export class ServerResponse {
    status: u16,
    status_text: &[]u8,
    headers: ServerHeaders,
    body: &[]u8,
    owns_body: bool,
    is_streaming: bool,
    fn text(allocator: std.mem.Allocator, status: u16, content: &[]u8): !ServerResponse;
    fn json(allocator: std.mem.Allocator, status: u16, json_body: &[]u8): !ServerResponse;
    fn html(allocator: std.mem.Allocator, status: u16, html_body: &[]u8): !ServerResponse;
    fn empty(status: u16): ServerResponse;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn statusTextFor(code: u16): &[]u8;
export class ServerOptions {
    port: u16,
    hostname: &[]u8,
    silent: bool,
    manual: bool,
    graceful_shutdown: bool,
    force_timeout_ms: u64,
    max_request_body_size: usize,
    trust_proxy: TrustProxyConfig,
    tls: TlsOptions?,
    fetch: ServerHandlerFn?,
    on_error: ErrorHandlerFn?,
}

export class QueryParam {
    key: &[]u8,
    value: &[]u8,
}

export class FastSearchParams {
    params: std.ArrayList(QueryParam),
    fn parse(allocator: std.mem.Allocator, raw_search: &[]u8): !FastSearchParams;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(key: &[]u8): (&[]u8)?;
    fn has(key: &[]u8): bool;
    fn append(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn percentDecode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class FastURL {
    href: &[]u8,
    protocol: &[]u8,
    username: &[]u8,
    password: &[]u8,
    hostname: &[]u8,
    port: &[]u8,
    host: &[]u8,
    pathname: &[]u8,
    search: &[]u8,
    hash: &[]u8,
    owned_buf: &[]u8,
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !FastURL;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn origin(allocator: std.mem.Allocator): ![]u8;
    fn searchParams(allocator: std.mem.Allocator): !FastSearchParams;
    fn effectivePort(): u16;
    fn formatHref(allocator: std.mem.Allocator): ![]u8;
}

export fn buildServerUrl(allocator: std.mem.Allocator, is_tls: bool, hostname: &[]u8, port: u16): ![]u8;
export fn ipv4FromMapped(address: &[]u8): &[]u8;
export fn isLoopbackAddress(address: &[]u8): bool;
export fn isValidHostHeader(host: &[]u8): bool;
export fn forwardedHostHasPort(host: &[]u8): bool;
export fn isTrustedProxy(cfg: TrustProxyConfig, remote_address: (&[]u8)?): bool;
export fn splitForwardedList(allocator: std.mem.Allocator, header_value: &[]u8): !std.ArrayList([]const u8);
export fn trustedHops(allocator: std.mem.Allocator, cfg: TrustProxyConfig, peer: (&[]u8)?, forwarded_for: (&[]u8)?): !usize;
export fn forwardedHopValue(allocator: std.mem.Allocator, header_value: (&[]u8)?, hops: usize): !(&[]u8)?;
export fn resolveClientIP(allocator: std.mem.Allocator, cfg: TrustProxyConfig, peer: (&[]u8)?, forwarded_for: (&[]u8)?): !(&[]u8)?;
export fn applyTrustedProxy(allocator: std.mem.Allocator, req: &mut ServerRequest, cfg: TrustProxyConfig): !void;
export class BodyTooLargeInfo {
    status: u16,
    max_size: usize,
    received_size: usize,
    message: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn createBodyTooLargeError(allocator: std.mem.Allocator, max_request_body_size: usize, received: usize): !BodyTooLargeInfo;
export class BodyLimitOptions {
    max_request_body_size: usize,
    check_content_length: bool,
}

export class BodyLimitReader {
    max_size: usize,
    total_bytes: usize,
    exceeded: bool,
    buffer: std.ArrayList(u8),
    fn init(max_size: usize): BodyLimitReader;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushChunk(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn bytes(): &[]u8;
}

export fn checkRequestBodyLimit(req: &ServerRequest, options: BodyLimitOptions): void ! SrvxError;
export fn limitRequestBody(allocator: std.mem.Allocator, req: &ServerRequest, max_request_body_size: usize): !ServerResponse?;
export fn ansiWrap(allocator: std.mem.Allocator, code: &[]u8, text: &[]u8, reset: &[]u8): ![]u8;
export fn bold(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn gray(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn green(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn red(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn yellow(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn blue(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn cyan(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn magenta(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn ansiHyperlink(allocator: std.mem.Allocator, label: &[]u8, href: &[]u8): ![]u8;
export class PortAndHost {
    port: u16,
    hostname: &[]u8,
}

export fn resolvePortAndHost(port_opt: u16?, port_str_opt: (&[]u8)?, host_opt: (&[]u8)?): !PortAndHost;
export fn fmtURL(allocator: std.mem.Allocator, host: &[]u8, port: u16, secure: bool): !([]u8)?;
export fn formatListeningBanner(allocator: std.mem.Allocator, url: &[]u8, use_color: bool): ![]u8;
export class ResolvedTls {
    cert: &[]u8,
    key: &[]u8,
    passphrase: &[]u8,
    owns_cert: bool,
    owns_key: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn resolveCertOrKey(allocator: std.mem.Allocator, value: &[]u8): !([]u8)?;
export fn resolveTLSOptions(allocator: std.mem.Allocator, tls_opt: TlsOptions?, force_http: bool, require_https: bool): !ResolvedTls?;
export class WaitUntilTracker {
    pending: usize,
    completed: usize,
    flushed: bool,
    fn track(_: auto);
    fn settleOne(_: auto);
    fn waitAll(_: auto): usize;
    fn size(): usize;
}

export fn createWaitUntil(): WaitUntilTracker;
export class MiddlewarePipeline {
    middlewares: std.ArrayList(MiddlewareFn),
    error_handler: ErrorHandlerFn?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn prepend(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn setErrorHandler(_: auto, handler: ErrorHandlerFn);
    fn dispatch(allocator: std.mem.Allocator, req: &mut ServerRequest, terminal: ServerHandlerFn): ServerResponse ! AnyErr;
    fn len(): usize;
}

export class GracefulShutdownConfig {
    enabled: bool,
    graceful_timeout_sec: u32,
    silent: bool,
}

export enum ShutdownPhase {
    Running,
    Draining,
    Closed,
    ForceClosed
}

export class GracefulShutdownController {
    config: GracefulShutdownConfig,
    phase: ShutdownPhase,
    active_requests: usize,
    elapsed_ms: u64,
    fn init(config: GracefulShutdownConfig): GracefulShutdownController;
    fn beginRequest(_: auto): void ! SrvxError;
    fn endRequest(_: auto);
    fn initiateShutdown(_: auto): ShutdownPhase;
    fn tick(_: auto, delta_ms: u64): ShutdownPhase;
    fn forceClose(_: auto);
    fn isAccepting(): bool;
}

export class MtlsOptions {
    ca: &[]&[]u8,
    request_cert: bool,
    reject_unauthorized: bool,
}

export class MtlsValidationResult {
    resolved_cas: std.ArrayList([]u8),
    request_cert: bool,
    reject_unauthorized: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn validateMtlsSetup(allocator: std.mem.Allocator, runtime: RuntimeKind, tls_opt: TlsOptions?, mtls_opts: MtlsOptions): !MtlsValidationResult;
export fn enforceMtlsRequest(allocator: std.mem.Allocator, req: &ServerRequest, reject_unauthorized: bool): !ServerResponse?;
export class TracingOptions {
    fetch: bool,
    middleware: bool,
}

export enum TraceChannelKind {
    Request,
    Middleware
}

export class TraceRecord {
    channel: TraceChannelKind,
    method: &[]u8,
    url: &[]u8,
    runtime: &[]u8,
    middleware_index: usize?,
    status: u16,
    errored: bool,
    duration_ns: i128,
}

export class TracingCollector {
    options: TracingOptions,
    records: std.ArrayList(TraceRecord),
    fn init(options: TracingOptions): TracingCollector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordRequest(_: auto, allocator: std.mem.Allocator, req: &ServerRequest, status: u16, errored: bool, duration_ns: i128): !void;
    fn recordMiddleware(_: auto, allocator: std.mem.Allocator, req: &ServerRequest, mw_index: usize, status: u16, errored: bool, duration_ns: i128): !void;
    fn len(): usize;
    fn clear(_: auto);
}

export class LoggerOptions {
    batch: bool,
    colors: bool,
    max_batch_bytes: usize,
}

export fn formatStatusBadge(allocator: std.mem.Allocator, code: u16, use_colors: bool): ![]u8;
export fn formatTimestampHMS(buf: &mut [16]u8, epoch_secs: i64): &[]u8;
export fn formatAccessLogLine(allocator: std.mem.Allocator, epoch_secs: i64, method: &[]u8, url: &[]u8, status: u16, duration_ms: f64, use_colors: bool): ![]u8;
export class AccessLogger {
    options: LoggerOptions,
    pending: std.ArrayList(u8),
    flushed_history: std.ArrayList(u8),
    flush_count: usize,
    line_count: usize,
    draining: bool,
    cached_second: i64,
    cached_time: [16]u8,
    cached_time_len: usize,
    fn init(options: LoggerOptions): AccessLogger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn cachedTimestamp(_: auto, epoch_secs: i64): &[]u8;
    fn logRequest(_: auto, allocator: std.mem.Allocator, req: &ServerRequest, res: &ServerResponse, duration_ms: f64, epoch_secs: i64): !void;
    fn emit(_: auto, allocator: std.mem.Allocator, line: &[]u8): !void;
    fn flush(_: auto, allocator: std.mem.Allocator): !usize;
    fn flushSync(_: auto, allocator: std.mem.Allocator): !usize;
    fn onDrain(_: auto, allocator: std.mem.Allocator): !usize;
    fn pendingBytes(): usize;
    fn flushedOutput(): &[]u8;
}

export fn mimeTypeForExt(ext: &[]u8): &[]u8;
export fn isCompressibleMime(mime_type: &[]u8): bool;
export fn buildCacheControl(allocator: std.mem.Allocator, max_age_opt: i64?, immutable: bool): ![]u8;
export fn computeETag(allocator: std.mem.Allocator, size: u64, mtime_ms: i64, encoding: &[]u8): ![]u8;
export fn matchesIfNoneMatch(header: &[]u8, etag: &[]u8): bool;
export fn formatHttpDate(allocator: std.mem.Allocator, epoch_secs: i64): ![]u8;
export fn matchesIfRange(header: &[]u8, last_modified_http_date: &[]u8): bool;
export class ByteRange {
    start: usize,
    end: usize,
}

export enum RangeStatus {
    Invalid,
    Unsatisfiable,
    Satisfiable
}

export class RangeParseResult {
    status: RangeStatus,
    range: ByteRange,
}

export fn parseRange(header: &[]u8, size: usize): RangeParseResult;
export class EncodingSpec {
    name: &[]u8,
    ext: &[]u8,
}

export fn parseAcceptEncoding(allocator: std.mem.Allocator, header_opt: (&[]u8)?, served: &[]EncodingSpec): !std.ArrayList(EncodingSpec);
export fn isDeniedDotPath(rel_path: &[]u8, allow_all_dots: bool, allowed_dots: &[]&[]u8): bool;
export fn hasPathTraversal(rel_path: &[]u8): bool;
export class StaticOptions {
    dir: &[]u8,
    allow_all_dotfiles: bool,
    allowed_dotfiles: &[]&[]u8,
    precompressed_encodings: bool,
    last_modified: bool,
    etag: bool,
    ranges: bool,
    max_age: i64?,
    immutable: bool,
    render_html: RenderHtmlFn?,
}

export class StaticServer {
    options: StaticOptions,
    fn init(options: StaticOptions): StaticServer;
    fn handle(allocator: std.mem.Allocator, req: &ServerRequest): !ServerResponse?;
}

export fn safeStatusText(allocator: std.mem.Allocator, status_text: &[]u8): ![]u8;
export fn isBodylessStatus(status: u16): bool;
export fn isNullBodyStatus(status: u16): bool;
export fn isHopByHopHeader(name: &[]u8): bool;
export fn isNonJoinedHeader(name: &[]u8): bool;
export fn isValidHeaderName(name: &[]u8): bool;
export fn isValidAbsoluteForm(target: &[]u8): bool;
export fn stripTransferEncoding(allocator: std.mem.Allocator, headers: &mut ServerHeaders);
export class NodeRawRequest {
    method: &[]u8,
    url: &[]u8,
    http_version: &[]u8,
    raw_headers: std.ArrayList(HeaderPair),
    body: &[]u8,
    owns_body: bool,
    remote_address: (&[]u8)?,
    is_encrypted: bool,
    destroyed: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRawHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export class NodeRawResponse {
    status_code: u16,
    status_message: &[]u8,
    owns_status_message: bool,
    headers_sent: bool,
    writable_ended: bool,
    destroyed: bool,
    headers: ServerHeaders,
    body_chunks: std.ArrayList(u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn writeHead(_: auto, allocator: std.mem.Allocator, status: u16, status_text: &[]u8, hdrs: &ServerHeaders): !void;
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn end(_: auto);
    fn failResponse(_: auto, allocator: std.mem.Allocator): !void;
    fn body(): &[]u8;
}

export fn buildNodeRequestHeaders(allocator: std.mem.Allocator, raw: &NodeRawRequest): !ServerHeaders;
export fn buildNodeRequestUrl(allocator: std.mem.Allocator, raw: &NodeRawRequest): ![]u8;
export fn nodeToServerRequest(allocator: std.mem.Allocator, raw: &NodeRawRequest, trust_proxy: TrustProxyConfig): !ServerRequest;
export fn sendNodeResponse(allocator: std.mem.Allocator, node_res: &mut NodeRawResponse, web_res: &ServerResponse): !void;
export fn fetchNodeHandler(allocator: std.mem.Allocator, handler: NodeRawHandlerFn, web_req: &ServerRequest): !ServerResponse;
export fn toNodeHandler(allocator: std.mem.Allocator, fetch_handler: ServerHandlerFn, raw_req: &NodeRawRequest, raw_res: &mut NodeRawResponse, trust_proxy: TrustProxyConfig, max_body_size: usize): !void;
export class NodeServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    shutdown: GracefulShutdownController,
    wait_tracker: WaitUntilTracker,
    listening: bool,
    bound_port: u16,
    bound_host: &[]u8,
    is_tls: bool,
    fn init(options: ServerOptions): NodeServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn serve(_: auto);
    fn url(allocator: std.mem.Allocator): !([]u8)?;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn handleRaw(_: auto, allocator: std.mem.Allocator, raw_req: &NodeRawRequest, raw_res: &mut NodeRawResponse): !void;
    fn close(_: auto, force: bool);
}

export class AwsLambdaContext {
    function_name: &[]u8,
    function_version: &[]u8,
    invoked_function_arn: &[]u8,
    memory_limit_mb: &[]u8,
    aws_request_id: &[]u8,
    log_group_name: &[]u8,
    remaining_time_ms: u32,
    callback_waits_for_empty_event_loop: bool,
}

export fn createMockContext(): AwsLambdaContext;
export enum AwsEventVersion {
    V1,
    V2,
    Alb
}

export class AwsLambdaEvent {
    version: AwsEventVersion,
    http_method: &[]u8,
    path: &[]u8,
    raw_query_string: (&[]u8)?,
    domain_name: &[]u8,
    source_ip: (&[]u8)?,
    headers: ServerHeaders,
    query_params: std.ArrayList(HeaderPair),
    cookies: std.ArrayList([]const u8),
    body: (&[]u8)?,
    owns_body: bool,
    is_base64_encoded: bool,
    alb_multi_value_headers: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addQueryParam(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn addCookie(_: auto, allocator: std.mem.Allocator, cookie: &[]u8): !void;
}

export class AwsLambdaResult {
    status_code: u16,
    headers: ServerHeaders,
    multi_value_set_cookies: std.ArrayList([]u8),
    cookies: std.ArrayList([]u8),
    body: &[]u8,
    owns_body: bool,
    is_base64_encoded: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isTextContentType(content_type: &[]u8): bool;
export fn splitCookieHeader(allocator: std.mem.Allocator, value: &[]u8): !std.ArrayList([]u8);
export fn stringifyAwsQuery(allocator: std.mem.Allocator, params: &[]HeaderPair): ![]u8;
export fn awsEventURL(allocator: std.mem.Allocator, event: &AwsLambdaEvent, hops: usize): ![]u8;
export fn awsRequest(allocator: std.mem.Allocator, event: &AwsLambdaEvent, trust_proxy: TrustProxyConfig): !ServerRequest;
export fn responseToAwsResult(allocator: std.mem.Allocator, resp: &ServerResponse, event: &AwsLambdaEvent): !AwsLambdaResult;
export fn awsResultToResponse(allocator: std.mem.Allocator, result: &AwsLambdaResult): !ServerResponse;
export fn requestToAwsEvent(allocator: std.mem.Allocator, req: &ServerRequest): !AwsLambdaEvent;
export fn handleLambdaEvent(allocator: std.mem.Allocator, fetch_handler: ServerHandlerFn, event: &AwsLambdaEvent, trust_proxy: TrustProxyConfig): !AwsLambdaResult;
export class AwsLambdaServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    fn init(options: ServerOptions): AwsLambdaServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn handleEvent(_: auto, allocator: std.mem.Allocator, event: &AwsLambdaEvent): !AwsLambdaResult;
}

export class GenericServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    wait_tracker: WaitUntilTracker,
    closed: bool,
    fn init(options: ServerOptions): GenericServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto);
}

export class BunServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    shutdown: GracefulShutdownController,
    wait_tracker: WaitUntilTracker,
    listening: bool,
    reuse_port: bool,
    fn init(options: ServerOptions): BunServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn serve(_: auto);
    fn url(allocator: std.mem.Allocator): !([]u8)?;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto, force: bool);
}

export class DenoServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    shutdown: GracefulShutdownController,
    wait_tracker: WaitUntilTracker,
    listening: bool,
    fn init(options: ServerOptions): DenoServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn serve(_: auto);
    fn url(allocator: std.mem.Allocator): !([]u8)?;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto);
}

export class CloudflareServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    listener_registered: bool,
    fn init(options: ServerOptions): CloudflareServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn serve(_: auto);
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto);
}

export class BunnyServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    listening: bool,
    fn init(options: ServerOptions): BunnyServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto);
}

export class ServiceWorkerServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    active: bool,
    fn init(options: ServerOptions): ServiceWorkerServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn serve(_: auto);
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto);
}

export class UniversalServer {
    runtime: RuntimeKind,
    options: ServerOptions,
    pipeline: MiddlewarePipeline,
    shutdown: GracefulShutdownController,
    wait_tracker: WaitUntilTracker,
    listening: bool,
    fn init(runtime: RuntimeKind, options: ServerOptions): UniversalServer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn use(_: auto, allocator: std.mem.Allocator, mw: MiddlewareFn): !void;
    fn url(allocator: std.mem.Allocator): !([]u8)?;
    fn fetch(_: auto, allocator: std.mem.Allocator, req: &mut ServerRequest): !ServerResponse;
    fn close(_: auto, force: bool);
}

export fn createServer(options: ServerOptions): UniversalServer;
export enum CliMode {
    Serve,
    Fetch
}

export class CliOptions {
    mode: CliMode,
    help: bool,
    version: bool,
    prod: bool,
    tls: bool,
    verbose: bool,
    entry: (&[]u8)?,
    dir: (&[]u8)?,
    port: (&[]u8)?,
    host: (&[]u8)?,
    hostname: (&[]u8)?,
    static_dir: (&[]u8)?,
    import_loader: (&[]u8)?,
    cert: (&[]u8)?,
    key: (&[]u8)?,
    method: (&[]u8)?,
    data: (&[]u8)?,
    url: &[]u8,
    headers: std.ArrayList([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseCliArgs(allocator: std.mem.Allocator, args: &[]&[]u8): !CliOptions;
export class ResolvedEntry {
    found: bool,
    path: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn resolveServerEntry(allocator: std.mem.Allocator, dir: &[]u8, explicit_entry: (&[]u8)?): !ResolvedEntry;
export fn escapeHtml(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn renderErrorHtml(allocator: std.mem.Allocator, prod: bool, error_message: &[]u8, status: u16, title: &[]u8): !ServerResponse;
export class ResponseFormat {
    is_binary: bool,
    encoding: &[]u8,
}

export fn getResponseFormat(resp: &ServerResponse): ResponseFormat;
export fn formatUsage(allocator: std.mem.Allocator, command: &[]u8): ![]u8;
export fn executeCliFetch(allocator: std.mem.Allocator, cli_opts: &CliOptions, handler: ServerHandlerFn): !ServerResponse;
