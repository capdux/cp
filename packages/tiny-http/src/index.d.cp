// Type definitions for CP

export class HTTPVersion {
    major: u8,
    minor: u8,
    fn init(major: u8, minor: u8): HTTPVersion;
    fn http10(): HTTPVersion;
    fn http11(): HTTPVersion;
    fn parse(raw: &[]u8): !HTTPVersion;
    fn eql(other: HTTPVersion): bool;
    fn isAtLeast(major: u8, minor: u8): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export enum MethodKind {
    Get,
    Head,
    Post,
    Put,
    Delete,
    Connect,
    Options,
    Trace,
    Patch,
    NonStandard
}

export class Method {
    kind: MethodKind,
    custom: &[]u8,
    fn get(): Method;
    fn head(): Method;
    fn post(): Method;
    fn put(): Method;
    fn delete(): Method;
    fn connect(): Method;
    fn options(): Method;
    fn trace(): Method;
    fn patch(): Method;
    fn nonStandard(raw: &[]u8): Method;
    fn fromStr(raw: &[]u8): !Method;
    fn asStr(): &[]u8;
    fn eql(other: Method): bool;
    fn isIdempotent(): bool;
}

export class StatusCode {
    code: u16,
    fn init(code: u16): StatusCode;
    fn asU16(): u16;
    fn isInformational(): bool;
    fn isSuccess(): bool;
    fn isRedirection(): bool;
    fn isClientError(): bool;
    fn isServerError(): bool;
    fn forbidsBody(): bool;
    fn defaultReasonPhrase(): &[]u8;
}

export class HeaderField {
    raw: []u8,
    fn init(alloc: std.mem.Allocator, field_name: &[]u8): !HeaderField;
    fn asStr(): &[]u8;
    fn equiv(other: &[]u8): bool;
    fn eql(other: HeaderField): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Header {
    field: HeaderField,
    value: []u8,
    fn fromBytes(alloc: std.mem.Allocator, field_bytes: &[]u8, value_bytes: &[]u8): !Header;
    fn fromStr(alloc: std.mem.Allocator, line: &[]u8): !Header;
    fn clone(alloc: std.mem.Allocator): !Header;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TransferEncoding {
    Identity,
    Chunked
}

export fn isTokenChar(c: u8): bool;
export fn formatHttpDateFromEpoch(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8;
export fn formatCurrentHttpDate(alloc: std.mem.Allocator): ![]u8;
export fn parseUsizeStrict(raw: &[]u8): !usize;
export class ByteBuffer {
    alloc: std.mem.Allocator,
    data: []u8,
    len: usize,
    fn init(alloc: std.mem.Allocator): ByteBuffer;
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn isEmpty(): bool;
    fn ensureCapacity(_: auto, needed: usize): !void;
    fn appendSlice(_: auto, bytes: &[]u8): !void;
    fn appendByte(_: auto, b: u8): !void;
    fn clear(_: auto);
    fn consumeFront(_: auto, n: usize);
    fn toOwnedSlice(_: auto): ![]u8;
    fn deinit(_: auto);
}

export class EqualReader {
    source: &[]u8,
    pos: usize,
    remaining: usize,
    fn init(source: &[]u8, expected_size: usize): EqualReader;
    fn bytesRemaining(): usize;
    fn isFinished(): bool;
    fn read(_: auto, out: []u8): !usize;
    fn readAll(_: auto, dst: &mut ByteBuffer): !usize;
}

export class FusedReader {
    source: &[]u8,
    pos: usize,
    done: bool,
    fn init(source: &[]u8): FusedReader;
    fn isFused(): bool;
    fn read(_: auto, out: []u8): usize;
}

export class SequentialReader {
    segments: [4]&[]u8,
    seg_count: usize,
    cur_seg: usize,
    cur_off: usize,
    fn init(): SequentialReader;
    fn addSegment(_: auto, seg: &[]u8): !void;
    fn read(_: auto, out: []u8): usize;
}

export class ChunkedDecodeResult {
    decoded: ByteBuffer,
    consumed_bytes: usize,
    fn deinit(_: auto);
}

export fn decodeChunked(alloc: std.mem.Allocator, raw: &[]u8): !ChunkedDecodeResult;
export fn encodeChunked(alloc: std.mem.Allocator, payload: &[]u8, chunk_size: usize, dst: &mut ByteBuffer): !void;
export fn MessagesQueue(comptime T: type): type;
export class CustomStream {
    read_buf: ByteBuffer,
    read_pos: usize,
    write_buf: ByteBuffer,
    closed: bool,
    fn init(alloc: std.mem.Allocator): CustomStream;
    fn fromIncoming(alloc: std.mem.Allocator, incoming: &[]u8): !CustomStream;
    fn read(_: auto, out: []u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writtenBytes(): &[]u8;
    fn close(_: auto);
    fn deinit(_: auto);
}

export class RefinedTcpStream {
    fd: c_int,
    read_closed: bool,
    write_closed: bool,
    fn fromFd(fd: c_int): RefinedTcpStream;
    fn isOpen(): bool;
    fn read(_: auto, out: []u8): !usize;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn shutdownRead(_: auto);
    fn shutdownWrite(_: auto);
    fn close(_: auto);
}

export class TaskItem {
    func: TaskFn,
    ctx: usize,
}

export class TaskPool {
    queue: MessagesQueue(TaskItem),
    completed: std.atomic.Value(usize),
    active: std.atomic.Value(usize),
    fn init(alloc: std.mem.Allocator, capacity: usize): !TaskPool;
    fn spawn(_: auto, func: TaskFn, ctx: usize): !void;
    fn runOne(_: auto): bool;
    fn drainAll(_: auto): usize;
    fn completedCount(): usize;
    fn pendingCount(_: auto): usize;
    fn deinit(_: auto);
}

export enum SslBackend {
    None,
    OpenSsl,
    Rustls
}

export enum TlsVersion {
    Tls12,
    Tls13
}

export class SslConfig {
    certificate_pem: &[]u8,
    private_key_pem: &[]u8,
    ca_chain_pem: (&[]u8)?,
    backend: SslBackend,
    min_version: TlsVersion,
    max_version: TlsVersion,
    require_client_cert: bool,
    fn init(cert_pem: &[]u8, key_pem: &[]u8): SslConfig;
    fn withBackend(backend: SslBackend): SslConfig;
    fn withCaChain(ca_pem: &[]u8): SslConfig;
    fn withClientAuth(require: bool): SslConfig;
    fn validate(): !void;
}

export class SslContext {
    config: SslConfig,
    active: bool,
    fn init(cfg: SslConfig): !SslContext;
    fn isSecure(): bool;
    fn backendName(): &[]u8;
}

export class SocketAddr {
    ip: [4]u8,
    port: u16,
    fn init(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddr;
    fn localhost(port: u16): SocketAddr;
    fn any(port: u16): SocketAddr;
    fn parse(raw: &[]u8): !SocketAddr;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: SocketAddr): bool;
    fn toSockaddrIn(): std.c.sockaddr.in;
    fn fromSockaddrIn(sa: std.c.sockaddr.in): SocketAddr;
}

export enum ListenAddrKind {
    Ip,
    Unix
}

export class ConfigListenAddr {
    kind: ListenAddrKind,
    ip_addr: SocketAddr,
    unix_path: &[]u8,
    fn fromIp(addr: SocketAddr): ConfigListenAddr;
    fn fromUnix(path: &[]u8): ConfigListenAddr;
}

export class TcpListener {
    fd: c_int,
    local_addr: SocketAddr,
    fn bind(addr: SocketAddr): !TcpListener;
    fn getLocalAddr(): SocketAddr;
    fn accept(_: auto): !Connection;
    fn acceptTimeout(_: auto, timeout_ms: i32): !Connection?;
    fn close(_: auto);
}

export fn tcpConnect(addr: SocketAddr): !RefinedTcpStream;
export enum ConnectionKind {
    Tcp,
    Custom
}

export class Connection {
    kind: ConnectionKind,
    tcp: RefinedTcpStream,
    custom: CustomStream?,
    remote_addr: SocketAddr,
    fn fromTcp(stream: RefinedTcpStream, peer: SocketAddr): Connection;
    fn fromCustom(stream: CustomStream, peer: SocketAddr): Connection;
    fn read(_: auto, out: []u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn close(_: auto);
    fn deinit(_: auto);
}

export class Response {
    alloc: std.mem.Allocator,
    status_code: StatusCode,
    headers: [MAX_HEADERS_PER_MSG]Header,
    headers_len: usize,
    body: ByteBuffer,
    data_length: usize?,
    chunked_threshold: usize,
    force_chunked: bool,
    fn init(alloc: std.mem.Allocator, status: StatusCode, data: &[]u8, data_length: usize?, chunked_threshold: usize?): !Response;
    fn fromData(alloc: std.mem.Allocator, data: &[]u8): !Response;
    fn fromString(alloc: std.mem.Allocator, text: &[]u8): !Response;
    fn fromMemory(alloc: std.mem.Allocator, data: &[]u8): !Response;
    fn fromFile(alloc: std.mem.Allocator, file_path: &[]u8): !Response;
    fn empty(alloc: std.mem.Allocator, status_code: u16): Response;
    fn addHeader(_: auto, hdr: Header): !void;
    fn addHeaderBytes(_: auto, field_name: &[]u8, value: &[]u8): !void;
    fn setStatusCode(_: auto, code: u16);
    fn setChunkedThreshold(_: auto, threshold: usize);
    fn setForceChunked(_: auto, enable: bool);
    fn hasHeader(field_name: &[]u8): bool;
    fn getHeader(field_name: &[]u8): (&[]u8)?;
    fn bodySlice(): &[]u8;
    fn chooseTransferEncoding(http_version: HTTPVersion, do_not_send_body: bool): TransferEncoding;
    fn rawPrint(http_version: HTTPVersion, do_not_send_body: bool, upgrade: (&[]u8)?, keep_alive: bool, dst: &mut ByteBuffer): !void;
    fn deinit(_: auto);
}

export class Request {
    alloc: std.mem.Allocator,
    method: Method,
    custom_method_buf: ([]u8)?,
    url: []u8,
    http_version: HTTPVersion,
    headers: [MAX_HEADERS_PER_MSG]Header,
    headers_len: usize,
    body: ByteBuffer,
    body_length: usize?,
    remote_addr: SocketAddr?,
    secure: bool,
    expect_100_continue: bool,
    responded: bool,
    conn: (&mut Connection)?,
    fn init(alloc: std.mem.Allocator, method: Method, url: &[]u8, http_version: HTTPVersion, remote_addr: SocketAddr?, secure: bool): !Request;
    fn attachConnection(_: auto, conn: &mut Connection);
    fn addHeader(_: auto, hdr: Header): !void;
    fn getMethod(): Method;
    fn getUrl(): &[]u8;
    fn getHttpVersion(): HTTPVersion;
    fn headerCount(): usize;
    fn getHeaderAt(index: usize): Header?;
    fn getHeader(field_name: &[]u8): (&[]u8)?;
    fn hasHeader(field_name: &[]u8): bool;
    fn contentLength(): !usize?;
    fn isChunked(): bool;
    fn wantsKeepAlive(): bool;
    fn getBodyLength(): usize?;
    fn getRemoteAddr(): SocketAddr?;
    fn isSecure(): bool;
    fn asReader(): EqualReader;
    fn bodyBytes(): &[]u8;
    fn sendContinueIfNeeded(_: auto): !void;
    fn respondToBuffer(_: auto, response: &Response, out_buf: &mut ByteBuffer): !void;
    fn respond(_: auto, response: &Response): !void;
    fn upgrade(_: auto, protocol: &[]u8, response: &Response): !void;
    fn deinit(_: auto);
}

export class RequestLine {
    method: Method,
    url: &[]u8,
    version: HTTPVersion,
}

export fn parseRequestLine(line: &[]u8): !RequestLine;
export class ParsedRequestOutcome {
    request: Request,
    bytes_consumed: usize,
}

export fn parseRequestFromBytes(alloc: std.mem.Allocator, raw_bytes: &[]u8, remote_addr: SocketAddr?, secure: bool): !ParsedRequestOutcome;
export class ClientConnection {
    alloc: std.mem.Allocator,
    conn: Connection,
    read_buf: ByteBuffer,
    secure: bool,
    closed: bool,
    requests_served: usize,
    fn init(alloc: std.mem.Allocator, conn: Connection, secure: bool): ClientConnection;
    fn readNextRequest(_: auto): !Request?;
    fn deinit(_: auto);
}

export class TestRequest {
    alloc: std.mem.Allocator,
    method: Method,
    path: &[]u8,
    http_version: HTTPVersion,
    headers: [MAX_HEADERS_PER_MSG]Header,
    headers_len: usize,
    body: ByteBuffer,
    remote_addr: SocketAddr,
    https: bool,
    chunked: bool,
    fn new(alloc: std.mem.Allocator): TestRequest;
    fn withMethod(_: auto, m: Method);
    fn withPath(_: auto, p: &[]u8);
    fn withHttpVersion(_: auto, v: HTTPVersion);
    fn withHeader(_: auto, field_name: &[]u8, value: &[]u8): !void;
    fn withBody(_: auto, payload: &[]u8): !void;
    fn withRemoteAddr(_: auto, addr: SocketAddr);
    fn withHttps(_: auto);
    fn withChunked(_: auto);
    fn intoRequest(_: auto): !Request;
    fn intoRawHttpBytes(_: auto): !ByteBuffer;
    fn deinit(_: auto);
}

export class ServerConfig {
    addr: ConfigListenAddr,
    ssl: SslConfig?,
    max_connections: usize,
    read_timeout_ms: i32,
    fn http(addr: SocketAddr): ServerConfig;
    fn https(addr: SocketAddr, ssl_cfg: SslConfig): ServerConfig;
}

export class Server {
    alloc: std.mem.Allocator,
    listener: TcpListener,
    ssl_ctx: SslContext?,
    unblocked: std.atomic.Value(bool),
    total_requests: std.atomic.Value(usize),
    fn http(alloc: std.mem.Allocator, addr_str: &[]u8): !Server;
    fn https(alloc: std.mem.Allocator, addr_str: &[]u8, ssl_cfg: SslConfig): !Server;
    fn fromConfig(alloc: std.mem.Allocator, cfg: ServerConfig): !Server;
    fn fromListener(alloc: std.mem.Allocator, listener: TcpListener, ssl_cfg: SslConfig?): !Server;
    fn serverAddr(): SocketAddr;
    fn isSecure(): bool;
    fn unblock(_: auto);
    fn isUnblocked(): bool;
    fn requestsServed(): usize;
    fn handleOneConnection(_: auto, timeout_ms: i32, handler: RequestHandlerFn): !usize;
    fn acceptClientTimeout(_: auto, timeout_ms: i32): !ClientConnection?;
    fn deinit(_: auto);
}

export class HeaderList {
    alloc: std.mem.Allocator,
    items: [MAX_HEADERS_PER_MSG]Header,
    len: usize,
    fn init(alloc: std.mem.Allocator): HeaderList;
    fn append(_: auto, field_name: &[]u8, value: &[]u8): !void;
    fn set(_: auto, field_name: &[]u8, value: &[]u8): !void;
    fn get(field_name: &[]u8): (&[]u8)?;
    fn contains(field_name: &[]u8): bool;
    fn countMatching(field_name: &[]u8): usize;
    fn removeAll(_: auto, field_name: &[]u8): usize;
    fn writeTo(dst: &mut ByteBuffer): !void;
    fn deinit(_: auto);
}

export class PathAndQuery {
    path: &[]u8,
    query: (&[]u8)?,
}

export fn splitPathAndQuery(target: &[]u8): PathAndQuery;
export fn percentDecode(alloc: std.mem.Allocator, raw: &[]u8, plus_as_space: bool): ![]u8;
export fn findQueryParam(query: &[]u8, key: &[]u8): (&[]u8)?;
export class ByteRange {
    start: usize,
    end_inclusive: usize,
    fn length(): usize;
    fn formatContentRange(alloc: std.mem.Allocator, total_len: usize): ![]u8;
}

export fn parseByteRange(header_val: &[]u8, total_len: usize): ByteRange?;
export enum ContentEncoding {
    Identity,
    Gzip,
    Deflate,
    Brotli
}

export fn negotiateContentEncoding(accept_hdr: &[]u8): ContentEncoding;
export fn findCookie(cookie_header: &[]u8, cookie_name: &[]u8): (&[]u8)?;
export class HttpDateParts {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
}

export fn parseHttpDate(raw: &[]u8): HttpDateParts?;
export class ServerStats {
    connections_accepted: std.atomic.Value(u64),
    requests_served: std.atomic.Value(u64),
    keep_alive_reuses: std.atomic.Value(u64),
    parse_errors: std.atomic.Value(u64),
    bytes_received: std.atomic.Value(u64),
    bytes_sent: std.atomic.Value(u64),
    fn init(): ServerStats;
    fn recordConnection(_: auto);
    fn recordRequest(_: auto);
    fn recordKeepAliveReuse(_: auto);
    fn recordParseError(_: auto);
    fn addBytesReceived(_: auto, n: u64);
    fn addBytesSent(_: auto, n: u64);
    fn snapshotRequests(): u64;
    fn snapshotConnections(): u64;
}

export fn guessContentType(path: &[]u8): &[]u8;
