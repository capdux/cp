// Type definitions for CP

export fn serializeCookie(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8, opts: CookieOptions): ![]u8;
export class Base64Id {
    sequenceNumber: u32,
    state: u64,
    fn init(seed: u64): Base64Id;
    fn nextByte(_: auto): u8;
    fn generateId(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class ServerRequest {
    alloc: std.mem.Allocator,
    method: []u8,
    url: []u8,
    path: []u8,
    remoteAddress: []u8,
    headers: std.ArrayList(HeaderKV),
    query: std.ArrayList(QueryKV),
    body: []u8,
    is_upgrade: bool,
    fn init(alloc: std.mem.Allocator, method: &[]u8, url: &[]u8, remote: &[]u8): !ServerRequest;
    fn deinit(_: auto);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn getQuery(key: &[]u8): (&[]u8)?;
    fn setBody(_: auto, data: &[]u8): !void;
    fn protocolRevision(): u8;
}

export class ServerResponse {
    alloc: std.mem.Allocator,
    statusCode: u16,
    headers: std.ArrayList(HeaderKV),
    body: std.ArrayList(u8),
    ended: bool,
    headersSent: bool,
    fn init(alloc: std.mem.Allocator): ServerResponse;
    fn deinit(_: auto);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn writeHead(_: auto, status: u16);
    fn write(_: auto, data: &[]u8): !void;
    fn end(_: auto, data: &[]u8): !void;
}

export fn trimWhitespace(s: &[]u8): &[]u8;
export fn packetTypeToV3Char(pt: PacketType): u8?;
export fn packetTypeFromV3Char(c: u8): PacketType?;
export fn packetTypeToV3Byte(pt: PacketType): u8?;
export fn packetTypeFromV3Byte(b: u8): PacketType?;
export fn encodePacketV3(alloc: std.mem.Allocator, pkt: Packet, supportsBinary: bool): !V3Encoded;
export fn encodeBase64PacketV3(alloc: std.mem.Allocator, pkt: Packet): ![]u8;
export fn decodePacketV3(alloc: std.mem.Allocator, data: &[]u8, is_binary: bool): !Packet;
export fn decodeBase64PacketV3(alloc: std.mem.Allocator, msg: &[]u8): !Packet;
export fn encodePayloadV3(alloc: std.mem.Allocator, packets: &[]Packet, supportsBinary: bool): !V3Encoded;
export fn encodePayloadAsBinaryV3(alloc: std.mem.Allocator, packets: &[]Packet): ![]u8;
export fn decodePayloadV3(alloc: std.mem.Allocator, data: &[]u8): ![]Packet;
export fn decodePayloadAsBinaryV3(alloc: std.mem.Allocator, data: &[]u8): ![]Packet;
export fn ucs2Decode(alloc: std.mem.Allocator, input: &[]u16): ![]u21;
export fn utf8EncodeCodepoint(alloc: std.mem.Allocator, cp: u21, out: &mut std.ArrayList(u8)): !void;
export class ServerTransport {
    alloc: std.mem.Allocator,
    kind: ServerTransportKind,
    protocol: u8,
    sid: ([]u8)?,
    readyState: ServerTransportReadyState,
    writable: bool,
    discarded: bool,
    supportsBinary: bool,
    maxHttpBufferSize: usize,
    events: std.ArrayList(ServerTransportEvent),
    sent_frames: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, kind: ServerTransportKind, protocol: u8, max_http_buf: usize): ServerTransport;
    fn deinit(_: auto);
    fn name(): &[]u8;
    fn handlesUpgrades(): bool;
    fn supportsFraming(): bool;
    fn setSid(_: auto, sid: &[]u8): !void;
    fn discard(_: auto);
    fn emitEvent(_: auto, kind: ServerTransportEventKind, pt: PacketType, data: &[]u8, detail: &[]u8): !void;
    fn onPacket(_: auto, pkt: Packet): !void;
    fn onData(_: auto, data: &[]u8, is_binary: bool): !void;
    fn onError(_: auto, msg: &[]u8, desc: &[]u8): !void;
    fn onClose(_: auto): !void;
    fn close(_: auto): !void;
    fn clearEvents(_: auto);
}

export class ServerPolling {
    base: ServerTransport,
    has_poll_req: bool,
    has_data_req: bool,
    should_close: bool,
    is_jsonp: bool,
    jsonp_head: ([]u8)?,
    is_uws: bool,
    fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerPolling;
    fn initJsonp(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize, j_index: &[]u8): !ServerPolling;
    fn initUws(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerPolling;
    fn deinit(_: auto);
    fn onRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse): !void;
    fn onPollRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse): !void;
    fn onDataRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse): !void;
    fn onDataPayload(_: auto, payload: &[]u8, is_binary: bool): !void;
    fn writePackets(_: auto, packets: &[]Packet, res: &mut ServerResponse): !void;
    fn wrapJsonp(raw: &[]u8): ![]u8;
    fn doClose(_: auto, res: (&mut ServerResponse)?): !void;
}

export class ServerWebSocket {
    base: ServerTransport,
    is_uws: bool,
    perMessageDeflate: bool,
    closed_code: u16,
    fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebSocket;
    fn initUws(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebSocket;
    fn deinit(_: auto);
    fn writePackets(_: auto, packets: &[]Packet): !void;
    fn onMessage(_: auto, data: &[]u8, is_binary: bool): !void;
    fn closeWithCode(_: auto, code: u16): !void;
}

export class ServerWebTransport {
    base: ServerTransport,
    session_active: bool,
    fn init(alloc: std.mem.Allocator, protocol: u8, max_http_buf: usize): ServerWebTransport;
    fn deinit(_: auto);
    fn writePackets(_: auto, packets: &[]Packet): !void;
    fn onStreamMessage(_: auto, data: &[]u8, is_binary: bool): !void;
    fn close(_: auto): !void;
}

export class ServerSocket {
    alloc: std.mem.Allocator,
    id: []u8,
    protocol: u8,
    remoteAddress: []u8,
    readyState: ServerSocketReadyState,
    upgrading: bool,
    upgraded: bool,
    timing: SocketTimingConfig,
    next_ping_ms: i64,
    ping_timeout_ms: i64,
    upgrade_deadline_ms: i64,
    transport: ServerActiveTransport,
    writeBuffer: std.ArrayList(ServerQueuedPacket),
    events: std.ArrayList(ServerSocketEvent),
    fn init(alloc: std.mem.Allocator, id: &[]u8, protocol: u8, remote: &[]u8, timing: SocketTimingConfig): !ServerSocket;
    fn deinit(_: auto);
    fn emit(_: auto, kind: ServerSocketEventKind, data: &[]u8, detail: &[]u8): !void;
    fn setTransport(_: auto, transport: ServerActiveTransport);
    fn formatHandshakeJson(upgrades: &[]&[]u8): ![]u8;
    fn onOpen(_: auto, upgrades: &[]&[]u8, now_ms: i64): !void;
    fn schedulePing(_: auto, now_ms: i64);
    fn resetPingTimeout(_: auto, now_ms: i64, timeout_ms: u64);
    fn tick(_: auto, now_ms: i64, res: (&mut ServerResponse)?): !bool;
    fn onPacket(_: auto, pkt: Packet, now_ms: i64, res: (&mut ServerResponse)?): !void;
    fn maybeUpgrade(_: auto, next_transport: ServerActiveTransport, probe_data: &[]u8, now_ms: i64): !bool;
    fn sendMsg(_: auto, msg: &[]u8): !void;
    fn sendBinary(_: auto, data: &[]u8): !void;
    fn sendPacket(_: auto, ptype: PacketType, data: &[]u8, is_binary: bool): !void;
    fn flush(_: auto, res: (&mut ServerResponse)?): !void;
    fn onError(_: auto, reason: &[]u8): !void;
    fn close(_: auto, discard: bool): !void;
    fn onClose(_: auto, reason: &[]u8, desc: &[]u8): !void;
}

export class BaseServer {
    alloc: std.mem.Allocator,
    opts: ServerOptions,
    id_gen: Base64Id,
    clients: std.ArrayList(*ServerSocket),
    events: std.ArrayList(ServerEvent),
    closed: bool,
    is_uws: bool,
    fn init(alloc: std.mem.Allocator, opts: ServerOptions): BaseServer;
    fn deinit(_: auto);
    fn clientsCount(): usize;
    fn findClient(sid: &[]u8): (&mut ServerSocket)?;
    fn hasTransport(name: &[]u8): bool;
    fn upgrades(from_transport: &[]u8): !std.ArrayList([]const u8);
    fn verify(req: &ServerRequest, upgrade: bool): VerifyResult;
    fn applyCorsHeaders(_: auto, req: &ServerRequest, res: &mut ServerResponse): !void;
    fn sendErrorMessage(_: auto, res: &mut ServerResponse, code: ServerErrorCode): !void;
    fn handshake(_: auto, transport_name: &[]u8, req: &mut ServerRequest, res: (&mut ServerResponse)?, now_ms: i64): !&mut ServerSocket;
    fn handleRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse, now_ms: i64): !void;
    fn handleUpgrade(_: auto, req: &mut ServerRequest, now_ms: i64): !(&mut ServerSocket)?;
    fn removeClient(_: auto, sid: &[]u8): bool;
    fn close(_: auto): !void;
}

export class Server {
    base: BaseServer,
    port: u16,
    attached: bool,
    fn init(alloc: std.mem.Allocator, opts: ServerOptions): Server;
    fn deinit(_: auto);
    fn clientsCount(): usize;
    fn handleRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse, now_ms: i64): !void;
    fn handleUpgrade(_: auto, req: &mut ServerRequest, now_ms: i64): !(&mut ServerSocket)?;
    fn close(_: auto): !void;
}

export class uServer {
    base: BaseServer,
    fn init(alloc: std.mem.Allocator, opts: ServerOptions): uServer;
    fn deinit(_: auto);
    fn clientsCount(): usize;
    fn handleRequest(_: auto, req: &mut ServerRequest, res: &mut ServerResponse, now_ms: i64): !void;
    fn handleUpgrade(_: auto, req: &mut ServerRequest, now_ms: i64): !(&mut ServerSocket)?;
    fn close(_: auto): !void;
}

export fn listen(alloc: std.mem.Allocator, port: u16, opts: ServerOptions): Server;
export fn attach(alloc: std.mem.Allocator, opts: ServerOptions): Server;
export fn negotiateEncoding(accept_encoding: (&[]u8)?, cfg: HttpCompressionConfig, payload_len: usize): CompressionEncoding;
export fn computeWebSocketAccept(alloc: std.mem.Allocator, sec_key: &[]u8): ![]u8;
export class WebSocketResponse {
    alloc: std.mem.Allocator,
    statusCode: u16,
    statusMessage: &[]u8,
    headers: std.ArrayList(HeaderEntry),
    aborted: bool,
    finished: bool,
    fn init(alloc: std.mem.Allocator): WebSocketResponse;
    fn deinit(_: auto);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn writeUpgradeHandshake(_: auto, sec_ws_key: &[]u8, protocol: (&[]u8)?): ![]u8;
    fn writeError(_: auto, status: u16, msg: &[]u8): ![]u8;
}

export class MiddlewareChain {
    alloc: std.mem.Allocator,
    rules: std.ArrayList(MiddlewareRule),
    invocations: u64,
    rejections: u64,
    fn init(alloc: std.mem.Allocator): MiddlewareChain;
    fn deinit(_: auto);
    fn addRequireHeader(_: auto, name: &[]u8, header_name: &[]u8, prefix: (&[]u8)?): !void;
    fn addResponseHeader(_: auto, name: &[]u8, header_name: &[]u8, header_value: &[]u8): !void;
    fn addBlockOrigin(_: auto, name: &[]u8, origin: &[]u8): !void;
    fn run(_: auto, req: &ServerRequest, res: &mut ServerResponse): !MiddlewareVerdict;
    fn count(): usize;
}

export fn parseSessionId(payload: &[]u8): (&[]u8)?;
export fn findEntry(entries: &[]EntryPair, key: &[]u8): (&[]u8)?;
export fn errorCodeFromVerdict(v: MiddlewareVerdict): ServerErrorCode?;
export class ResponseWrapper {
    alloc: std.mem.Allocator,
    statusCode: u16,
    statusLine: &[]u8,
    corked: bool,
    aborted: bool,
    finished: bool,
    headers: std.ArrayList(HeaderPair),
    cork_buffer: std.ArrayList(u8),
    flushed_body: std.ArrayList(u8),
    max_backpressure: usize,
    fn init(alloc: std.mem.Allocator): ResponseWrapper;
    fn deinit(_: auto);
    fn writeStatus(_: auto, code: u16);
    fn writeHeader(_: auto, key: &[]u8, val: &[]u8): !void;
    fn getHeader(key: &[]u8): (&[]u8)?;
    fn cork(_: auto);
    fn uncork(_: auto): !void;
    fn writeChunk(_: auto, data: &[]u8): !UwsBackpressureState;
    fn end(_: auto, data: &[]u8): !void;
    fn abort(_: auto);
    fn getBufferedAmount(): usize;
    fn toServerResponse(_: auto): !ServerResponse;
}

export class UwsAppRouter {
    alloc: std.mem.Allocator,
    base_path: []u8,
    server: BaseServer,
    ws_idle_timeout_sec: u32,
    max_payload_length: usize,
    max_backpressure: usize,
    fn init(alloc: std.mem.Allocator, opts: ServerOptions): !UwsAppRouter;
    fn deinit(_: auto);
    fn matchesPath(req_path: &[]u8): bool;
    fn dispatchHttp(_: auto, req: &mut ServerRequest, wrapper: &mut ResponseWrapper, now_ms: i64): !void;
    fn dispatchUpgrade(_: auto, req: &mut ServerRequest, now_ms: i64): !(&mut ServerSocket)?;
    fn clientsCount(): usize;
    fn close(_: auto): !void;
}

export fn parseWsFrame(alloc: std.mem.Allocator, data: &[]u8, max_payload: usize): !WsParseResult?;
export fn encodeWsFrame(alloc: std.mem.Allocator, opcode: WsOpcode, payload: &[]u8, fin: bool, mask_key: [4]u8?): ![]u8;
export fn encodeWsClosePayload(alloc: std.mem.Allocator, code: WsCloseCode, reason: &[]u8): ![]u8;
export fn negotiatePerMessageDeflate(client_header: (&[]u8)?, cfg: PerMessageDeflateConfig): PerMessageDeflateNegotiation;
