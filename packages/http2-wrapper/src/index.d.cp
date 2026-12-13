// Type definitions for CP

export error Http2WrapperError { ErrInvalidArgType, ErrInvalidProtocol, ErrHttpHeadersSent, ErrInvalidHttpToken, ErrHttpInvalidHeaderValue, ErrInvalidChar, ErrHttp2NoSocketManipulation, BodyNotAllowedForMethod, SessionClosed, SessionDestroyed, MaxSessionsReached, MaxConcurrentStreamsReached, UnexpectedStatusCode, AlpnTimeout, InvalidUrl, InvalidProxyOptions, RequestAborted, RequestDestroyed, OutOfMemory }

export enum ErrorCode {
    ErrInvalidArgType,
    ErrInvalidProtocol,
    ErrHttpHeadersSent,
    ErrInvalidHttpToken,
    ErrHttpInvalidHeaderValue,
    ErrInvalidChar,
    ErrHttp2NoSocketManipulation,
    UnexpectedStatusCode,
    AlpnTimeout
}

export class ErrorInfo {
    code: ErrorCode,
    status_code: u16,
    message: &[]u8,
    owned: bool,
    fn codeName(): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn formatInvalidProtocolError(allocator: std.mem.Allocator, actual: &[]u8, expected: &[]u8): !ErrorInfo;
export fn formatHeadersSentError(allocator: std.mem.Allocator, action: &[]u8): !ErrorInfo;
export fn formatInvalidHttpTokenError(allocator: std.mem.Allocator, label: &[]u8, value: &[]u8): !ErrorInfo;
export fn formatInvalidHeaderValueError(allocator: std.mem.Allocator, value: &[]u8, name: &[]u8): !ErrorInfo;
export fn formatInvalidCharError(allocator: std.mem.Allocator, label: &[]u8, name: &[]u8): !ErrorInfo;
export fn formatUnexpectedStatusCodeError(allocator: std.mem.Allocator, status_code: u16, status_message: &[]u8): !ErrorInfo;
export fn formatAlpnTimeoutError(allocator: std.mem.Allocator, timeout_ms: u64): !ErrorInfo;
export fn isRequestPseudoHeader(header: &[]u8): bool;
export fn isValidHttpTokenChar(c: u8): bool;
export fn validateHeaderName(name: &[]u8): void ! Http2WrapperError;
export fn validateHeaderValue(name: &[]u8, value: &[]u8): void ! Http2WrapperError;
export fn isForbiddenHttp2Header(name_lower: &[]u8): bool;
export fn isIpv4Address(host: &[]u8): bool;
export fn isIpv6Address(host: &[]u8): bool;
export fn isIpAddress(host: &[]u8): bool;
export fn calculateServerName(host: &[]u8): &[]u8;
export fn toLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export class HeaderEntry {
    name: &[]u8,
    value: &[]u8,
}

export class HeaderMap {
    entries: std.ArrayList(HeaderEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn setRaw(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn remove(_: auto, allocator: std.mem.Allocator, name: &[]u8): bool;
    fn getHeaderNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn clone(allocator: std.mem.Allocator): !HeaderMap;
}

export class ParsedUrl {
    protocol: &[]u8,
    username: &[]u8,
    password: &[]u8,
    hostname: &[]u8,
    port: u16,
    explicit_port: bool,
    path: &[]u8,
}

export fn parseHttpUrl(raw: &[]u8): ParsedUrl ! Http2WrapperError;
export class ProxySocketHandle {
    encrypted: bool,
    destroyed: bool,
    timeout_ms: u64,
    no_delay: bool,
    keep_alive: bool,
    remote_address: (&[]u8)?,
    remote_port: u16?,
    alpn_protocol: &[]u8,
    fn allowDirectManipulation(): void ! Http2WrapperError;
}

export class Http2Constants {
    fn errorCodeName(code: u32): &[]u8;
}

export class EventForwarder {
    forwarded_events: std.ArrayList([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, event_name: &[]u8): !void;
    fn hasEvent(event_name: &[]u8): bool;
    fn count(): usize;
}

export fn defaultStatusMessage(code: u16): &[]u8;
export class IncomingMessage {
    status_code: u16,
    status_message: &[]u8,
    http_version: &[]u8,
    http_version_major: u8,
    http_version_minor: u8,
    complete: bool,
    aborted: bool,
    destroyed: bool,
    dumped: bool,
    high_water_mark: usize,
    timeout_ms: u64,
    headers: HeaderMap,
    trailers: HeaderMap,
    raw_headers: std.ArrayList([]const u8),
    raw_trailers: std.ArrayList([]const u8),
    body: std.ArrayList(u8),
    read_offset: usize,
    socket: ProxySocketHandle,
    fn init(socket: ProxySocketHandle, high_water_mark: usize): IncomingMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setStatus(_: auto, code: u16);
    fn addHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn addTrailer(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn pushBody(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn finish(_: auto);
    fn read(_: auto, max_len: usize): &[]u8;
    fn readAll(): &[]u8;
    fn setTimeout(_: auto, ms: u64);
    fn dump(_: auto);
    fn destroy(_: auto);
}

export class Http2Settings {
    header_table_size: u32,
    enable_push: bool,
    initial_window_size: u32,
    max_frame_size: u32,
    max_concurrent_streams: u32,
    max_header_list_size: u32,
    enable_connect_protocol: bool,
}

export class Http2Stream {
    id: u32,
    session_id: u64,
    request_headers: HeaderMap,
    response_headers: HeaderMap,
    request_body: std.ArrayList(u8),
    response_body: std.ArrayList(u8),
    closed: bool,
    destroyed: bool,
    aborted: bool,
    end_stream: bool,
    rst_code: u32,
    timeout_ms: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn end(_: auto);
    fn close(_: auto, rst_code: u32);
    fn destroy(_: auto);
}

export class Http2Session {
    id: u64,
    origin_key: &[]u8,
    server_name: &[]u8,
    alpn_protocol: &[]u8,
    remote_settings: Http2Settings,
    local_settings: Http2Settings,
    active_streams: u32,
    next_stream_id: u32,
    closed: bool,
    destroyed: bool,
    goaway_received: bool,
    socket: ProxySocketHandle,
    origin_set: std.ArrayList([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEmpty(): bool;
    fn canAcceptStream(): bool;
    fn openStream(_: auto, allocator: std.mem.Allocator, headers: HeaderMap): !Http2Stream;
    fn releaseStream(_: auto);
    fn addOrigin(_: auto, allocator: std.mem.Allocator, origin: &[]u8): !void;
    fn hasOrigin(origin: &[]u8): bool;
    fn close(_: auto);
    fn destroy(_: auto);
}

export class TlsCacheEntry {
    key: &[]u8,
    session_ticket: &[]u8,
    seq: u64,
}

export class TlsSessionCache {
    max_size: usize,
    entries: std.ArrayList(TlsCacheEntry),
    seq: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, key: &[]u8): (&[]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, ticket: &[]u8): !void;
}

export class SessionConnectOptions {
    servername: (&[]u8)?,
    reject_unauthorized: bool,
    alpn_protocol: &[]u8,
    max_concurrent_streams: u32,
    ca: (&[]u8)?,
    cert: (&[]u8)?,
    key: (&[]u8)?,
    min_version: (&[]u8)?,
    max_version: (&[]u8)?,
}

export class AgentOptions {
    timeout_ms: u64,
    max_sessions: usize,
    max_empty_sessions: usize,
    max_cached_tls_sessions: usize,
}

export class Http2Agent {
    timeout_ms: u64,
    max_sessions: usize,
    max_empty_sessions: usize,
    protocol: &[]u8,
    settings: Http2Settings,
    sessions: std.ArrayList(Http2Session),
    tls_session_cache: TlsSessionCache,
    next_session_id: u64,
    destroyed: bool,
    fn init(options: AgentOptions): Http2Agent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn normalizeOptions(allocator: std.mem.Allocator, opts: SessionConnectOptions): ![]u8;
    fn sessionCount(): usize;
    fn emptySessionCount(): usize;
    fn closeEmptySessions(_: auto, max_to_close: usize): usize;
    fn formatOriginKey(allocator: std.mem.Allocator, parsed: ParsedUrl, norm: &[]u8): ![]u8;
    fn getSessionIndex(_: auto, allocator: std.mem.Allocator, origin_url: &[]u8, opts: SessionConnectOptions): !usize;
    fn request(_: auto, allocator: std.mem.Allocator, origin_url: &[]u8, opts: SessionConnectOptions, headers: HeaderMap): !Http2Stream;
    fn releaseStream(_: auto, session_id: u64);
    fn destroy(_: auto);
}

export class PendingQueueEntry {
    origin_key: &[]u8,
    normalized_options: &[]u8,
    completed: bool,
    destroyed: bool,
    waiting_count: usize,
}

export class PendingSessionQueue {
    entries: std.ArrayList(PendingQueueEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueue(_: auto, allocator: std.mem.Allocator, origin_key: &[]u8, norm_opts: &[]u8): !usize;
    fn complete(_: auto, origin_key: &[]u8, norm_opts: &[]u8): bool;
    fn destroyAll(_: auto);
    fn pendingCount(): usize;
}

export class RequestOptions {
    protocol: (&[]u8)?,
    hostname: (&[]u8)?,
    host: (&[]u8)?,
    port: u16?,
    path: (&[]u8)?,
    method: (&[]u8)?,
    headers: &[]HeaderEntry,
    timeout_ms: u64,
    reject_unauthorized: bool,
    servername: (&[]u8)?,
    alpn_protocols: &[]&[]u8,
}

export class ClientRequest {
    origin: &[]u8,
    headers: HeaderMap,
    body: std.ArrayList(u8),
    headers_sent: bool,
    finished: bool,
    aborted: bool,
    destroyed: bool,
    timeout_ms: u64,
    no_delay: bool,
    keep_alive: bool,
    socket: ProxySocketHandle,
    stream: Http2Stream?,
    response: IncomingMessage?,
    connect_options: SessionConnectOptions,
    fn init(allocator: std.mem.Allocator, url_str: (&[]u8)?, options: RequestOptions): !ClientRequest;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn method(): &[]u8;
    fn setMethod(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn path(): &[]u8;
    fn setPath(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn host(): &[]u8;
    fn mustNotHaveABody(): bool;
    fn setHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn hasHeader(name: &[]u8): bool;
    fn removeHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8): !bool;
    fn getHeaderNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn write(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn flushHeaders(_: auto, allocator: std.mem.Allocator, agent: &mut Http2Agent): !void;
    fn end(_: auto, allocator: std.mem.Allocator, agent: &mut Http2Agent, final_chunk: (&[]u8)?): !void;
    fn deliverResponse(_: auto, allocator: std.mem.Allocator, status_code: u16, resp_headers: &[]HeaderEntry, resp_body: &[]u8, trailers: &[]HeaderEntry): !&mut IncomingMessage;
    fn setTimeout(_: auto, ms: u64);
    fn setNoDelay(_: auto, no_delay: bool);
    fn setSocketKeepAlive(_: auto, enable: bool);
    fn abort(_: auto);
    fn destroy(_: auto);
}

export fn request(allocator: std.mem.Allocator, url_str: &[]u8, options: RequestOptions): !ClientRequest;
export fn get(allocator: std.mem.Allocator, url_str: &[]u8, options: RequestOptions, agent: &mut Http2Agent): !ClientRequest;
export enum ProtocolKind {
    Http1,
    Https1,
    Http2
}

export class ResolveProtocolResult {
    alpn_protocol: &[]u8,
    timeout: bool,
    reused_socket: bool,
}

export class ProtocolCacheEntry {
    key: &[]u8,
    alpn_protocol: &[]u8,
    seq: u64,
}

export class ProtocolCache {
    max_size: usize,
    entries: std.ArrayList(ProtocolCacheEntry),
    seq: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, key: &[]u8): (&[]u8)?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, proto: &[]u8): !void;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class AutoRequestOptions {
    request: RequestOptions,
    resolve_protocol: AlpnProbeFn?,
    resolve_protocol_timeout_ms: u64,
}

export class AutoRequestResult {
    protocol_kind: ProtocolKind,
    alpn_protocol: &[]u8,
    request: ClientRequest,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AutoResolver {
    protocol_cache: ProtocolCache,
    probe_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buildCacheKey(allocator: std.mem.Allocator, host: &[]u8, port: u16, alpn_protocols: &[]&[]u8): ![]u8;
    fn resolveProtocol(_: auto, allocator: std.mem.Allocator, host: &[]u8, port: u16, servername: (&[]u8)?, alpn_protocols: &[]&[]u8, probe: AlpnProbeFn?): !ResolveProtocolResult;
    fn autoRequest(_: auto, allocator: std.mem.Allocator, url_str: &[]u8, options: AutoRequestOptions): !AutoRequestResult;
}

export class ProxyOptions {
    url: &[]u8,
    headers: &[]HeaderEntry,
    raw: bool,
    reject_unauthorized: bool,
}

export class ProxyConnectResponse {
    status_code: u16,
    status_message: &[]u8,
}

export class ProxyTunnelResult {
    target_authority: &[]u8,
    proxy_protocol: &[]u8,
    status_code: u16,
    encrypted: bool,
    raw_tunnel: bool,
    proxy_authorization: (&[]u8)?,
    socket: ProxySocketHandle,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getAuthorizationHeaderValue(allocator: std.mem.Allocator, parsed_proxy: ParsedUrl): !(&[]u8)?;
export fn validateProxyOptions(options: ProxyOptions): ParsedUrl ! Http2WrapperError;
export class HttpOverHttp2 {
    proxy_options: ProxyOptions,
    encrypted_target: bool,
    fn init(proxy_options: ProxyOptions, encrypted_target: bool): HttpOverHttp2 ! Http2WrapperError;
    fn createConnection(allocator: std.mem.Allocator, target_host: &[]u8, target_port: u16, agent: &mut Http2Agent, connect_fn: ProxyConnectFn?): !ProxyTunnelResult;
}

export fn createHttpsOverHttp2(proxy_options: ProxyOptions): HttpOverHttp2 ! Http2WrapperError;
export class Http2OverHttp {
    agent: Http2Agent,
    proxy_options: ProxyOptions,
    fn init(agent_options: AgentOptions, proxy_options: ProxyOptions): Http2OverHttp ! Http2WrapperError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn createConnection(allocator: std.mem.Allocator, origin_url: &[]u8, connect_fn: ProxyConnectFn?): !ProxyTunnelResult;
}

export class Http2OverHttp2 {
    agent: Http2Agent,
    proxy_options: ProxyOptions,
    fn init(agent_options: AgentOptions, proxy_options: ProxyOptions): Http2OverHttp2 ! Http2WrapperError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn createConnection(_: auto, allocator: std.mem.Allocator, origin_url: &[]u8, connect_fn: ProxyConnectFn?): !ProxyTunnelResult;
}

