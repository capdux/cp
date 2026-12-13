// Type definitions for CP

export fn parseUri(alloc: std.mem.Allocator, raw: &[]u8): !ParsedUri;
export fn encodeQueryString(alloc: std.mem.Allocator, params: &[]QueryParam): ![]u8;
export fn decodeQueryString(alloc: std.mem.Allocator, qs: &[]u8): !std.ArrayList(QueryParam);
export fn appendPercentEncoded(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), input: &[]u8): !void;
export fn percentDecodeAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn utf8Length(str: &[]u8): usize;
export fn byteLength(data: &[]u8): usize;
export fn randomString(alloc: std.mem.Allocator, seed: u64): ![]u8;
export fn parseSetCookie(alloc: std.mem.Allocator, header: &[]u8, now_ms: i64): !CookieEntry?;
export class CookieJar {
    alloc: std.mem.Allocator,
    cookies: std.ArrayList(CookieEntry),
    fn init(alloc: std.mem.Allocator): CookieJar;
    fn deinit(_: auto);
    fn parseCookies(_: auto, headers: &[]&[]u8, now_ms: i64): !void;
    fn buildCookieHeader(_: auto, now_ms: i64): ![]u8;
    fn count(): usize;
}

export fn isAsciiSafe(s: &[]u8): bool;
export class Transport {
    alloc: std.mem.Allocator,
    kind: TransportKind,
    opts: TransportOptions,
    readyState: TransportReadyState,
    writable: bool,
    supportsBinary: bool,
    query: std.ArrayList(QueryParam),
    events: std.ArrayList(TransportEvent),
    sent_wire: std.ArrayList([]u8),
    seq_counter: u64,
    fn init(alloc: std.mem.Allocator, kind: TransportKind, opts: TransportOptions): Transport;
    fn deinit(_: auto);
    fn name(): &[]u8;
    fn setQueryParam(_: auto, key: &[]u8, value: &[]u8): !void;
    fn emitEvent(_: auto, kind: TransportEventKind, ptype: PacketType, data: &[]u8, code: i32): !void;
    fn onError(_: auto, reason: &[]u8, code: i32): !void;
    fn open(_: auto): !void;
    fn close(_: auto): !void;
    fn onOpen(_: auto): !void;
    fn onData(_: auto, raw: &[]u8, is_binary: bool): !void;
    fn onPacket(_: auto, pkt: Packet): !void;
    fn onClose(_: auto, reason: &[]u8): !void;
    fn buildUri(_: auto, schema: &[]u8): ![]u8;
    fn clearEvents(_: auto);
}

export class Polling {
    base: Transport,
    polling: bool,
    paused: bool,
    should_close: bool,
    pending_requests: std.ArrayList(XhrRequest),
    use_fetch: bool,
    fn init(alloc: std.mem.Allocator, opts: TransportOptions): Polling;
    fn deinit(_: auto);
    fn uri(_: auto): ![]u8;
    fn open(_: auto): !void;
    fn poll(_: auto): !void;
    fn doPoll(_: auto): !void;
    fn onPollResponse(_: auto, status: u16, body: &[]u8): !void;
    fn onData(_: auto, payload: &[]u8): !void;
    fn write(_: auto, packets: &[]Packet): !void;
    fn doWrite(_: auto, payload: &[]u8): !void;
    fn onWriteComplete(_: auto, status: u16): !void;
    fn pause(_: auto): bool;
    fn close(_: auto): !void;
}

export class Fetch {
    polling: Polling,
    fn init(alloc: std.mem.Allocator, opts: TransportOptions): Fetch;
    fn deinit(_: auto);
    fn open(_: auto): !void;
    fn write(_: auto, packets: &[]Packet): !void;
    fn close(_: auto): !void;
}

export class XHR {
    polling: Polling,
    is_node: bool,
    fn init(alloc: std.mem.Allocator, opts: TransportOptions): XHR;
    fn initNode(alloc: std.mem.Allocator, opts: TransportOptions): XHR;
    fn deinit(_: auto);
    fn open(_: auto): !void;
    fn write(_: auto, packets: &[]Packet): !void;
    fn close(_: auto): !void;
}

export class WebSocketTransport {
    base: Transport,
    is_node: bool,
    connected: bool,
    subprotocol: ([]u8)?,
    close_code: u16,
    close_reason: ([]u8)?,
    fn init(alloc: std.mem.Allocator, opts: TransportOptions): WebSocketTransport;
    fn initNode(alloc: std.mem.Allocator, opts: TransportOptions): WebSocketTransport;
    fn deinit(_: auto);
    fn uri(_: auto): ![]u8;
    fn open(_: auto): !void;
    fn onSocketOpen(_: auto): !void;
    fn onSocketMessage(_: auto, data: &[]u8, is_binary: bool): !void;
    fn write(_: auto, packets: &[]Packet): !void;
    fn onSocketClose(_: auto, code: u16, reason: &[]u8): !void;
    fn close(_: auto): !void;
}

export class WebTransportClient {
    base: Transport,
    connected: bool,
    stream_open: bool,
    fn init(alloc: std.mem.Allocator, opts: TransportOptions): WebTransportClient;
    fn deinit(_: auto);
    fn uri(_: auto): ![]u8;
    fn open(_: auto): !void;
    fn onSessionReady(_: auto): !void;
    fn write(_: auto, packets: &[]Packet): !void;
    fn onStreamData(_: auto, data: &[]u8, is_binary: bool): !void;
    fn close(_: auto): !void;
}

export class Socket {
    alloc: std.mem.Allocator,
    opts: SocketOptions,
    hostname: []u8,
    port: u16,
    secure: bool,
    path: []u8,
    ipv6: bool,
    id: ([]u8)?,
    readyState: SocketReadyState,
    upgrading: bool,
    upgraded: bool,
    pingInterval: u64,
    pingTimeout: u64,
    maxPayload: usize,
    last_ping_ms: i64,
    ping_deadline_ms: i64,
    prevBufferLen: usize,
    transports: std.ArrayList(TransportKind),
    upgrades: std.ArrayList(TransportKind),
    writeBuffer: std.ArrayList(QueuedPacket),
    query: std.ArrayList(QueryParam),
    events: std.ArrayList(SocketEvent),
    cookieJar: CookieJar,
    transport: ActiveTransport,
    probing_transport: TransportKind?,
    priorWebsocketSuccess: bool,
    fn init(alloc: std.mem.Allocator, uri_str: (&[]u8)?, opts: SocketOptions): !Socket;
    fn deinit(_: auto);
    fn emit(_: auto, kind: SocketEventKind, data: &[]u8, detail: &[]u8, tk: TransportKind?): !void;
    fn makeTransportOptions(): TransportOptions;
    fn open(_: auto): !void;
    fn setTransport(_: auto, kind: TransportKind): !void;
    fn filterUpgrades(server_upgrades: &[]TransportKind): !std.ArrayList(TransportKind);
    fn onPacket(_: auto, pkt: Packet, now_ms: i64): !void;
    fn onHandshake(_: auto, data: &HandshakeData, now_ms: i64): !void;
    fn onOpen(_: auto, now_ms: i64): !void;
    fn resetPingTimeout(_: auto, now_ms: i64);
    fn checkPingTimeout(_: auto, now_ms: i64): !bool;
    fn probe(_: auto, kind: TransportKind): !void;
    fn completeProbeUpgrade(_: auto, kind: TransportKind, probe_reply: &[]u8): !bool;
    fn send(_: auto, msg: &[]u8): !void;
    fn sendBinary(_: auto, data: &[]u8): !void;
    fn write(_: auto, msg: &[]u8): !void;
    fn sendPacket(_: auto, ptype: PacketType, data: &[]u8, is_binary: bool): !void;
    fn flush(_: auto): !void;
    fn getWritablePackets(): ![]Packet;
    fn onDrain(_: auto): !void;
    fn close(_: auto): !void;
    fn onClose(_: auto, reason: &[]u8, desc: &[]u8): !void;
    fn clearEvents(_: auto);
}

export fn parseHandshakeJson(alloc: std.mem.Allocator, json: &[]u8): !HandshakeData;
export fn createSocket(alloc: std.mem.Allocator, uri_str: (&[]u8)?, opts: SocketOptions): !Socket;
