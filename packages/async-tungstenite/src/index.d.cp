// Type definitions for CP

export enum IoErrorKind {
    NotFound = 0,
    PermissionDenied = 1,
    ConnectionRefused = 2,
    ConnectionReset = 3,
    ConnectionAborted = 4,
    NotConnected = 5,
    AddrInUse = 6,
    AddrNotAvailable = 7,
    BrokenPipe = 8,
    AlreadyExists = 9,
    WouldBlock = 10,
    InvalidInput = 11,
    InvalidData = 12,
    TimedOut = 13,
    WriteZero = 14,
    Interrupted = 15,
    UnexpectedEof = 16,
    Unsupported = 17,
    Other = 18
}

export class IoError {
    kind: IoErrorKind,
    message: &[]u8,
    fn fromKind(kind: IoErrorKind): IoError;
    fn new(kind: IoErrorKind, message: &[]u8): IoError;
    fn wouldBlock(): IoError;
    fn unexpectedEof(): IoError;
    fn other(message: &[]u8): IoError;
    fn isWouldBlock(): bool;
    fn isEof(): bool;
}

export enum UrlError {
    TlsFeatureNotEnabled = 0,
    NoHostName = 1,
    UnableToConnect = 2,
    UnsupportedUrlScheme = 3,
    EmptyHostName = 4,
    NoPathOrQuery = 5,
    InvalidUri = 6,
    InvalidPort = 7
}

export enum ProtocolError {
    WrongHttpMethod = 0,
    WrongHttpVersion = 1,
    MissingConnectionUpgradeHeader = 2,
    MissingUpgradeWebSocketHeader = 3,
    MissingSecWebSocketVersionHeader = 4,
    MissingSecWebSocketKey = 5,
    SecWebSocketAcceptKeyMismatch = 6,
    JunkAfterRequest = 7,
    CustomResponseSuccessful = 8,
    InvalidHeader = 9,
    HandshakeIncomplete = 10,
    HttparseError = 11,
    SendAfterClosing = 12,
    ReceivedAfterClosing = 13,
    NonZeroReservedBits = 14,
    UnmaskedFrameFromClient = 15,
    MaskedFrameFromServer = 16,
    FragmentedControlFrame = 17,
    ControlFrameTooBig = 18,
    UnknownControlFrameType = 19,
    UnknownDataFrameType = 20,
    UnexpectedContinueFrame = 21,
    ExpectedFragment = 22,
    ResetWithoutClosingHandshake = 23,
    InvalidOpcode = 24,
    InvalidCloseSequence = 25
}

export enum CapacityError {
    TooManyHeaders = 0,
    MessageTooLong = 1,
    WriteBufferFull = 2
}

export enum TlsError {
    InvalidDnsName = 0,
    HandshakeFailed = 1,
    ConnectorBuildFailed = 2,
    NativeCertLoadFailed = 3,
    PlatformVerifierFailed = 4,
    OpenSslError = 5,
    RustlsError = 6,
    NativeTlsError = 7,
    AsyncTlsError = 8
}

export enum WsErrorKind {
    ConnectionClosed = 0,
    AlreadyClosed = 1,
    Io = 2,
    Tls = 3,
    Capacity = 4,
    Protocol = 5,
    WriteBufferFull = 6,
    Utf8 = 7,
    AttackAttempt = 8,
    Url = 9,
    Http = 10,
    HttpFormat = 11
}

export class WsError {
    kind: WsErrorKind,
    io: IoError,
    url: UrlError,
    protocol: ProtocolError,
    capacity: CapacityError,
    tls: TlsError,
    http_status: u16,
    detail: &[]u8,
    fn connectionClosed(): WsError;
    fn alreadyClosed(): WsError;
    fn fromIo(io_err: IoError): WsError;
    fn wouldBlock(): WsError;
    fn fromUrl(url_err: UrlError): WsError;
    fn fromProtocol(proto_err: ProtocolError): WsError;
    fn fromCapacity(cap_err: CapacityError): WsError;
    fn fromTls(tls_err: TlsError): WsError;
    fn writeBufferFull(): WsError;
    fn utf8(): WsError;
    fn httpStatus(status: u16, reason: &[]u8): WsError;
    fn httpFormat(msg: &[]u8): WsError;
    fn isWouldBlock(): bool;
    fn isClosed(): bool;
    fn toIoError(): IoError;
    fn description(): &[]u8;
}

export enum HandshakeErrorKind {
    Interrupted = 0,
    Failure = 1
}

export class HandshakeError {
    kind: HandshakeErrorKind,
    failure: WsError,
    fn interrupted(): HandshakeError;
    fn fromWsError(e: WsError): HandshakeError;
    fn isInterrupted(): bool;
    fn intoWsError(): WsError;
}

export enum Opcode {
    Continue = 0,
    Text = 1,
    Binary = 2,
    Close = 8,
    Ping = 9,
    Pong = 10
}

export enum CloseCode {
    NormalClosure = 1000,
    GoingAway = 1001,
    ProtocolError = 1002,
    UnsupportedData = 1003,
    NoStatusReceived = 1005,
    AbnormalClosure = 1006,
    InvalidFramePayload = 1007,
    PolicyViolation = 1008,
    MessageTooBig = 1009,
    MissingExtension = 1010,
    InternalError = 1011
}

export class Mask {
    fn apply(buf: []u8, key: [4]u8);
}

export class ClosePayload {
    code: u16,
    reason: &[]u8,
    fn parse(payload: &[]u8): !ClosePayload;
    fn encode(dst: []u8, code: u16, reason: &[]u8): !usize;
}

export class FrameHeader {
    fin: bool,
    rsv1: bool,
    rsv2: bool,
    rsv3: bool,
    opcode: Opcode,
    masked: bool,
    payload_len: usize,
    mask_key: [4]u8,
    header_len: usize,
    fn encodedSize(): usize;
    fn encode(dst: []u8): !usize;
}

export enum Role {
    Server = 0,
    Client = 1
}

export enum Mode {
    Plain = 0,
    Tls = 1
}

export class CloseFrame {
    code: u16,
    reason: &[]u8,
    owned_reason: ([]u8)?,
    fn new(code: u16, reason: &[]u8): CloseFrame;
    fn normal(reason: &[]u8): CloseFrame;
    fn fromCode(code: CloseCode, reason: &[]u8): CloseFrame;
    fn cloneAlloc(alloc: std.mem.Allocator, code: u16, reason: &[]u8): !CloseFrame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn closeCode(): CloseCode?;
    fn isValidWire(): bool;
    fn encodePayload(dst: []u8): !usize;
    fn parsePayload(payload: &[]u8): !CloseFrame;
}

export class Frame {
    header: FrameHeader,
    payload: std.ArrayList(u8),
    fn init(opcode: Opcode, fin: bool): Frame;
    fn fromPayload(alloc: std.mem.Allocator, opcode: Opcode, bytes: &[]u8, fin: bool): !Frame;
    fn message(alloc: std.mem.Allocator, bytes: &[]u8, opcode: Opcode, is_final: bool): !Frame;
    fn ping(alloc: std.mem.Allocator, bytes: &[]u8): !Frame;
    fn pong(alloc: std.mem.Allocator, bytes: &[]u8): !Frame;
    fn close(alloc: std.mem.Allocator, frame: CloseFrame?): !Frame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn data(): &[]u8;
    fn setMask(_: auto, mask_key: [4]u8);
    fn clearMask(_: auto);
    fn encodeTo(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !usize;
}

export enum MessageKind {
    Text = 0,
    Binary = 1,
    Ping = 2,
    Pong = 3,
    Close = 4,
    Frame = 5
}

export class WsMessage {
    kind: MessageKind,
    data: std.ArrayList(u8),
    close_frame: CloseFrame?,
    raw_opcode: Opcode,
    fin: bool,
    fn makePayload(alloc: std.mem.Allocator, kind: MessageKind, op: Opcode, bytes: &[]u8): !WsMessage;
    fn text(alloc: std.mem.Allocator, s: &[]u8): !WsMessage;
    fn binary(alloc: std.mem.Allocator, bytes: &[]u8): !WsMessage;
    fn ping(alloc: std.mem.Allocator, bytes: &[]u8): !WsMessage;
    fn pong(alloc: std.mem.Allocator, bytes: &[]u8): !WsMessage;
    fn close(alloc: std.mem.Allocator, cf: CloseFrame?): !WsMessage;
    fn fromFrame(alloc: std.mem.Allocator, f: Frame): !WsMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !WsMessage;
    fn isText(): bool;
    fn isBinary(): bool;
    fn isPing(): bool;
    fn isPong(): bool;
    fn isClose(): bool;
    fn isFrame(): bool;
    fn isEmpty(): bool;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn asText(): (&[]u8)?;
    fn intoData(alloc: std.mem.Allocator): ![]u8;
    fn opcode(): Opcode;
}

export class WebSocketConfig {
    read_buffer_size: usize,
    write_buffer_size: usize,
    max_write_buffer_size: usize,
    max_message_size: usize?,
    max_frame_size: usize?,
    accept_unmasked_frames: bool,
    fn defaultConfig(): WebSocketConfig;
    fn readBufferSize(size: usize): WebSocketConfig;
    fn writeBufferSize(size: usize): WebSocketConfig;
    fn maxWriteBufferSize(size: usize): WebSocketConfig;
    fn maxMessageSize(size: usize?): WebSocketConfig;
    fn maxFrameSize(size: usize?): WebSocketConfig;
    fn acceptUnmaskedFrames(accept: bool): WebSocketConfig;
}

export class HeaderEntry {
    name: &[]u8,
    value: &[]u8,
    owned_name: ([]u8)?,
    owned_value: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpHeaders {
    entries: std.ArrayList(HeaderEntry),
    fn init(): HttpHeaders;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn append(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn insert(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn contains(name: &[]u8): bool;
    fn len(): usize;
}

export class UriParts {
    scheme: &[]u8,
    host: &[]u8,
    raw_host: &[]u8,
    port: u16?,
    path_and_query: &[]u8,
    is_ipv6: bool,
}

export fn parseWsUri(raw: &[]u8): !UriParts;
export class ClientRequest {
    uri: &[]u8,
    parts: UriParts,
    headers: HttpHeaders,
    fn fromUri(uri: &[]u8): !ClientRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hostHeader(buf: []u8): !&[]u8;
}

export class ServerResponse {
    status: u16,
    reason: &[]u8,
    headers: HttpHeaders,
    fn switchingProtocols(): ServerResponse;
    fn errorResponse(status: u16, reason: &[]u8): ServerResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn domain(request: ClientRequest): !&[]u8;
export fn port(request: ClientRequest): !u16;
export fn uriMode(uri: &[]u8): !Mode;
export enum PollStatus {
    Pending = 0,
    Ready = 1
}

export class PollSize {
    status: PollStatus,
    value: usize,
    err_val: IoError?,
    fn pending(): PollSize;
    fn readyOk(n: usize): PollSize;
    fn readyErr(e: IoError): PollSize;
    fn isPending(): bool;
    fn isReady(): bool;
    fn isOk(): bool;
}

export class PollUnit {
    status: PollStatus,
    err_val: IoError?,
    fn pending(): PollUnit;
    fn readyOk(): PollUnit;
    fn readyErr(e: IoError): PollUnit;
    fn isPending(): bool;
    fn isReady(): bool;
    fn isOk(): bool;
}

export class PollWsUnit {
    status: PollStatus,
    err_val: WsError?,
    fn pending(): PollWsUnit;
    fn readyOk(): PollWsUnit;
    fn readyErr(e: WsError): PollWsUnit;
    fn isPending(): bool;
    fn isReady(): bool;
    fn isOk(): bool;
}

export class IoResult {
    ok: bool,
    value: usize,
    err_val: IoError,
    fn success(n: usize): IoResult;
    fn failure(e: IoError): IoResult;
    fn wouldBlock(): IoResult;
    fn isWouldBlock(): bool;
}

export enum ContextWaker {
    Read = 0,
    Write = 1
}

export class AtomicWakerSlot {
    waker_id: u64,
    wake_count: u64,
    registered: bool,
    fn init(): AtomicWakerSlot;
    fn register(_: auto, id: u64);
    fn wake(_: auto);
    fn take(_: auto): u64?;
    fn isRegistered(): bool;
}

export class WakerProxy {
    read_waker: AtomicWakerSlot,
    write_waker: AtomicWakerSlot,
    fn init(): WakerProxy;
    fn wakeByRef(_: auto);
    fn totalWakes(): u64;
}

export class TaskContext {
    waker_id: u64,
    wake_invocations: u64,
    fn init(waker_id: u64): TaskContext;
    fn defaultContext(): TaskContext;
    fn wake(_: auto);
}

export class MemoryTransport {
    allocator: std.mem.Allocator,
    rx: std.ArrayList(u8),
    rx_pos: usize,
    tx: std.ArrayList(u8),
    closed_read: bool,
    closed_write: bool,
    pending_reads: usize,
    pending_writes: usize,
    max_read_chunk: usize,
    max_write_chunk: usize,
    flushed_count: usize,
    fn init(alloc: std.mem.Allocator): MemoryTransport;
    fn deinit(_: auto);
    fn pushIncoming(_: auto, data: &[]u8): !void;
    fn takeOutgoing(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn outgoingBytes(): &[]u8;
    fn clearOutgoing(_: auto);
    fn incomingAvailable(): usize;
    fn setPendingReads(_: auto, count: usize);
    fn setPendingWrites(_: auto, count: usize);
    fn setChunkLimits(_: auto, max_read: usize, max_write: usize);
    fn closeRead(_: auto);
    fn closeWrite(_: auto);
    fn pollRead(_: auto, cx: &mut TaskContext, buf: []u8): PollSize;
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
    fn pipeOutgoingTo(src: &mut MemoryTransport, dst: &mut MemoryTransport): !usize;
}

export class AllowStd {
    inner: MemoryTransport,
    read_waker_proxy: WakerProxy,
    write_waker_proxy: WakerProxy,
    fn new(inner: MemoryTransport, waker_id: u64): AllowStd;
    fn deinit(_: auto);
    fn setWaker(_: auto, kind: ContextWaker, waker_id: u64);
    fn setHandshakeWaker(_: auto, waker_id: u64);
    fn getRef(_: auto): *&MemoryTransport!;
    fn getMut(_: auto): &mut MemoryTransport;
    fn intoInner(): MemoryTransport;
    fn wakeReadProxy(_: auto);
    fn wakeWriteProxy(_: auto);
    fn read(_: auto, buf: []u8): IoResult;
    fn write(_: auto, buf: &[]u8): IoResult;
    fn flush(_: auto): IoResult;
}

export fn cvt(maybe_err: WsError?): PollWsUnit;
export enum TlsBackend {
    None = 0,
    NativeTls = 1,
    Rustls = 2,
    OpenSsl = 3,
    AsyncTls = 4
}

export enum StreamVariant {
    Plain = 0,
    NativeTls = 1,
    Rustls = 2,
    OpenSsl = 3,
    AsyncTls = 4
}

export class StreamMetrics {
    bytes_read: usize,
    bytes_written: usize,
    flush_calls: usize,
    close_calls: usize,
    tls_handshake_done: bool,
}

export class StreamSwitcher {
    variant: StreamVariant,
    transport: MemoryTransport,
    server_name: &[]u8,
    alpn_protocol: &[]u8,
    metrics: StreamMetrics,
    fn plain(transport: MemoryTransport): StreamSwitcher;
    fn tls(transport: MemoryTransport, tls_backend: TlsBackend, server_name: &[]u8): StreamSwitcher;
    fn deinit(_: auto);
    fn isPlain(): bool;
    fn isTls(): bool;
    fn mode(): Mode;
    fn backend(): TlsBackend;
    fn getMut(_: auto): &mut MemoryTransport;
    fn intoInner(): MemoryTransport;
    fn pollRead(_: auto, cx: &mut TaskContext, buf: []u8): PollSize;
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
}

export class MaybeTlsStream {
    inner: StreamSwitcher,
    fn plain(transport: MemoryTransport): MaybeTlsStream;
    fn nativeTls(transport: MemoryTransport, domain_name: &[]u8): MaybeTlsStream;
    fn rustls(transport: MemoryTransport, domain_name: &[]u8): MaybeTlsStream;
    fn openSsl(transport: MemoryTransport, domain_name: &[]u8): MaybeTlsStream;
    fn asyncTls(transport: MemoryTransport, domain_name: &[]u8): MaybeTlsStream;
    fn deinit(_: auto);
    fn isTls(): bool;
    fn variant(): StreamVariant;
    fn backend(): TlsBackend;
    fn serverName(): &[]u8;
    fn transportMut(_: auto): &mut MemoryTransport;
    fn intoTransport(): MemoryTransport;
    fn pollRead(_: auto, cx: &mut TaskContext, buf: []u8): PollSize;
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
}

export enum WebSocketStreamState {
    Open = 0,
    Closing = 1,
    Closed = 2,
    Faulted = 3
}

export class PollMessage {
    status: PollStatus,
    has_item: bool,
    message: WsMessage?,
    err_val: WsError?,
    fn pending(): PollMessage;
    fn readyEnd(): PollMessage;
    fn readyMessage(msg: WsMessage): PollMessage;
    fn readyErr(e: WsError): PollMessage;
    fn isPending(): bool;
    fn isReady(): bool;
    fn isEnd(): bool;
}

export class WebSocketCore {
    allocator: std.mem.Allocator,
    stream: AllowStd,
    role: Role,
    config: WebSocketConfig,
    read_buf: std.ArrayList(u8),
    read_pos: usize,
    write_buf: std.ArrayList(u8),
    write_pos: usize,
    frag_buf: std.ArrayList(u8),
    frag_opcode: Opcode,
    in_fragment: bool,
    sent_close: bool,
    received_close: bool,
    stream_state: WebSocketStreamState,
    fn fromRawSocket(alloc: std.mem.Allocator, stream: AllowStd, role: Role, config: WebSocketConfig?): WebSocketCore;
    fn fromPartiallyRead(alloc: std.mem.Allocator, stream: AllowStd, part: &[]u8, role: Role, config: WebSocketConfig?): !WebSocketCore;
    fn deinit(_: auto);
    fn unreadLen(): usize;
    fn pendingWriteLen(): usize;
    fn compactReadBuf(_: auto);
    fn compactWriteBuf(_: auto);
    fn encodeFrameToWriteBuf(_: auto, opcode: Opcode, fin: bool, payload: &[]u8): WsError?;
    fn flush(_: auto): WsError?;
    fn writeMessage(_: auto, msg: WsMessage): WsError?;
    fn closeWith(_: auto, cf: CloseFrame?): WsError?;
    fn pullMoreBytes(_: auto): WsError?;
    fn decodeHeader(buf: &[]u8): !FrameHeader?;
    fn readMessage(_: auto): PollMessage;
}

export class WebSocketStream {
    inner: WebSocketCore,
    closing: bool,
    ended: bool,
    ready: bool,
    fn new(core: WebSocketCore): WebSocketStream;
    fn fromRawSocket(alloc: std.mem.Allocator, transport: MemoryTransport, role: Role, config: WebSocketConfig?): WebSocketStream;
    fn fromPartiallyRead(alloc: std.mem.Allocator, transport: MemoryTransport, part: &[]u8, role: Role, config: WebSocketConfig?): !WebSocketStream;
    fn deinit(_: auto);
    fn getConfig(): WebSocketConfig;
    fn getMut(_: auto): &mut MemoryTransport;
    fn intoInner(): MemoryTransport;
    fn state(): WebSocketStreamState;
    fn isTerminated(): bool;
    fn isReady(): bool;
    fn pollNext(_: auto, cx: &mut TaskContext): PollMessage;
    fn pollReady(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn startSend(_: auto, item: WsMessage): WsError?;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn send(_: auto, cx: TaskContext, msg: WsMessage): PollWsUnit;
    fn close(_: auto, cx: &mut TaskContext, cf: CloseFrame?): PollWsUnit;
}

export class MessageSlot {
    msg: WsMessage?,
}

export fn sendHelper(ws: &mut WebSocketStream, slot: &mut MessageSlot, cx: &mut TaskContext): PollWsUnit;
export class SharedWebSocket {
    stream: WebSocketStream,
    pair_id: u64,
    ref_count: usize,
    fn create(alloc: std.mem.Allocator, stream: WebSocketStream, pair_id: u64): !*SharedWebSocket!;
}

export class SplitPair {
    sender: WebSocketSender,
    receiver: WebSocketReceiver,
}

export class WebSocketSender {
    shared: *SharedWebSocket!,
    pair_id: u64,
    fn isPairOf(other: WebSocketReceiver): bool;
    fn pollReady(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn startSend(_: auto, item: WsMessage): WsError?;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollWsUnit;
    fn send(_: auto, cx: TaskContext, msg: WsMessage): PollWsUnit;
    fn close(_: auto, cx: &mut TaskContext, cf: CloseFrame?): PollWsUnit;
}

export class WebSocketReceiver {
    shared: *SharedWebSocket!,
    pair_id: u64,
    fn isPairOf(other: WebSocketSender): bool;
    fn pollNext(_: auto, cx: &mut TaskContext): PollMessage;
    fn isTerminated(): bool;
}

export fn splitStream(alloc: std.mem.Allocator, stream: WebSocketStream): !SplitPair;
export fn reuniteStream(alloc: std.mem.Allocator, sender: WebSocketSender, receiver: WebSocketReceiver): WebSocketStream?;
export class Bytes {
    buf: std.ArrayList(u8),
    start: usize,
    end: usize,
    fn empty(): Bytes;
    fn copyFromSlice(alloc: std.mem.Allocator, data: &[]u8): !Bytes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn advance(_: auto, cnt: usize);
    fn truncate(_: auto, new_len: usize);
    fn clear(_: auto);
    fn clone(alloc: std.mem.Allocator): !Bytes;
    fn splitTo(_: auto, alloc: std.mem.Allocator, at: usize): !Bytes;
    fn splitOff(_: auto, alloc: std.mem.Allocator, at: usize): !Bytes;
    fn slice(alloc: std.mem.Allocator, start_idx: usize, end_idx: usize): !Bytes;
}

export class Utf8Bytes {
    inner: Bytes,
    fn empty(): Utf8Bytes;
    fn fromSlice(alloc: std.mem.Allocator, s: &[]u8): !Utf8Bytes;
    fn fromBytes(alloc: std.mem.Allocator, b: Bytes): !Utf8Bytes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): &[]u8;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class ReadBuf {
    storage: []u8,
    filled: usize,
    fn new(buf: []u8): ReadBuf;
    fn capacity(): usize;
    fn remaining(): usize;
    fn filledSlice(): &[]u8;
    fn unfilledSlice(_: auto): []u8;
    fn advance(_: auto, n: usize);
    fn clear(_: auto);
    fn putSlice(_: auto, src: &[]u8): usize;
}

export enum ByteWriterState {
    Open = 0,
    Closing = 1,
    Closed = 2
}

export class ByteWriter {
    allocator: std.mem.Allocator,
    stream: &mut WebSocketStream,
    state: ByteWriterState,
    pending_close: MessageSlot,
    fn new(alloc: std.mem.Allocator, stream: &mut WebSocketStream): ByteWriter;
    fn deinit(_: auto);
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollShutdown(_: auto, cx: &mut TaskContext): PollUnit;
}

export class ByteReader {
    allocator: std.mem.Allocator,
    stream: &mut WebSocketStream,
    buffered: Bytes?,
    fn new(alloc: std.mem.Allocator, stream: &mut WebSocketStream): ByteReader;
    fn deinit(_: auto);
    fn hasBuffered(): bool;
    fn pollRead(_: auto, cx: &mut TaskContext, out_buf: []u8): PollSize;
    fn pollReadBuf(_: auto, cx: &mut TaskContext, read_buf: &mut ReadBuf): PollUnit;
}

export fn convertWsError(e: WsError): IoError;
export enum HandshakeRoleKind {
    Client = 0,
    Server = 1
}

export enum HandshakePhase {
    Init = 0,
    Writing = 1,
    Reading = 2,
    Done = 3,
    Failed = 4
}

export class CallbackDecision {
    accept: bool,
    reject_status: u16,
    reject_reason: &[]u8,
    extra_headers: std.ArrayList(HeaderEntry),
    fn allow(): CallbackDecision;
    fn reject(status: u16, reason: &[]u8): CallbackDecision;
    fn addHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HeaderCallback {
    required_protocol: (&[]u8)?,
    extra_header_name: (&[]u8)?,
    extra_header_value: (&[]u8)?,
    reject_status: u16?,
    reject_reason: &[]u8,
    fn none(): HeaderCallback;
    fn withSubprotocol(proto: &[]u8): HeaderCallback;
    fn withExtraHeader(name: &[]u8, value: &[]u8): HeaderCallback;
    fn rejecting(status: u16, reason: &[]u8): HeaderCallback;
    fn evaluate(alloc: std.mem.Allocator, req_headers: HttpHeaders): !CallbackDecision;
}

export class NoCallback {
    fn instance(): HeaderCallback;
}

export class ClientHandshakeOutput {
    stream: WebSocketStream,
    response: ServerResponse,
}

export class ClientHandshakeResult {
    status: PollStatus,
    output: ClientHandshakeOutput?,
    err_val: WsError?,
    fn pending(): ClientHandshakeResult;
    fn readyOk(ws: WebSocketStream, resp: ServerResponse): ClientHandshakeResult;
    fn readyErr(e: WsError): ClientHandshakeResult;
    fn isPending(): bool;
    fn isReady(): bool;
}

export class ServerHandshakeResult {
    status: PollStatus,
    stream: WebSocketStream?,
    err_val: WsError?,
    fn pending(): ServerHandshakeResult;
    fn readyOk(ws: WebSocketStream): ServerHandshakeResult;
    fn readyErr(e: WsError): ServerHandshakeResult;
    fn isPending(): bool;
    fn isReady(): bool;
}

export class ClientHandshake {
    allocator: std.mem.Allocator,
    stream: AllowStd,
    config: WebSocketConfig?,
    phase: HandshakePhase,
    client_key: [24]u8,
    expected_accept: [28]u8,
    write_buf: std.ArrayList(u8),
    write_pos: usize,
    read_buf: std.ArrayList(u8),
    fn start(alloc: std.mem.Allocator, stream: AllowStd, request: ClientRequest, config: WebSocketConfig?): !ClientHandshake;
    fn deinit(_: auto);
    fn setWaker(_: auto, waker_id: u64);
    fn step(_: auto, cx: &mut TaskContext): ClientHandshakeResult;
}

export class ServerHandshake {
    allocator: std.mem.Allocator,
    stream: AllowStd,
    callback: HeaderCallback,
    config: WebSocketConfig?,
    phase: HandshakePhase,
    read_buf: std.ArrayList(u8),
    write_buf: std.ArrayList(u8),
    write_pos: usize,
    trailing_start: usize,
    fn start(alloc: std.mem.Allocator, stream: AllowStd, callback: HeaderCallback, config: WebSocketConfig?): ServerHandshake;
    fn deinit(_: auto);
    fn setWaker(_: auto, waker_id: u64);
    fn step(_: auto, cx: &mut TaskContext): ServerHandshakeResult;
}

export class MidClientHandshake {
    inner: ClientHandshake?,
    fn new(hs: ClientHandshake): MidClientHandshake;
    fn deinit(_: auto);
    fn poll(_: auto, cx: &mut TaskContext): ClientHandshakeResult;
}

export class MidServerHandshake {
    inner: ServerHandshake?,
    fn new(hs: ServerHandshake): MidServerHandshake;
    fn deinit(_: auto);
    fn poll(_: auto, cx: &mut TaskContext): ServerHandshakeResult;
}

export fn withoutHandshake(alloc: std.mem.Allocator, transport: MemoryTransport, role: Role, config: WebSocketConfig?): WebSocketStream;
export fn clientAsync(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport): !MidClientHandshake;
export fn clientAsyncWithConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, config: WebSocketConfig?): !MidClientHandshake;
export fn clientAsyncRequestWithConfig(alloc: std.mem.Allocator, request: ClientRequest, transport: MemoryTransport, config: WebSocketConfig?): !MidClientHandshake;
export fn acceptAsync(alloc: std.mem.Allocator, transport: MemoryTransport): MidServerHandshake;
export fn acceptAsyncWithConfig(alloc: std.mem.Allocator, transport: MemoryTransport, config: WebSocketConfig?): MidServerHandshake;
export fn acceptHdrAsync(alloc: std.mem.Allocator, transport: MemoryTransport, callback: HeaderCallback): MidServerHandshake;
export fn acceptHdrAsyncWithConfig(alloc: std.mem.Allocator, transport: MemoryTransport, callback: HeaderCallback, config: WebSocketConfig?): MidServerHandshake;
export enum TlsVersion {
    Tls12 = 0,
    Tls13 = 1
}

export enum RootCertSource {
    WebpkiRoots = 0,
    NativeCerts = 1,
    PlatformVerifier = 2,
    ManualRoots = 3
}

export class ServerName {
    raw: &[]u8,
    is_ip: bool,
    fn tryFrom(name: &[]u8): !ServerName;
    fn asStr(): &[]u8;
}

export class TlsConfig {
    backend: TlsBackend,
    root_certs: RootCertSource,
    min_version: TlsVersion,
    max_version: TlsVersion,
    verify_certificates: bool,
    verify_hostname: bool,
    alpn_protocol: &[]u8,
    manual_root_count: usize,
    fn defaultRustls(): TlsConfig;
    fn nativeTls(): TlsConfig;
    fn openSsl(): TlsConfig;
    fn asyncTls(): TlsConfig;
    fn dummy(): TlsConfig;
    fn withRootCertSource(src: RootCertSource): TlsConfig;
    fn withManualRoots(count: usize): TlsConfig;
    fn withDangerAcceptInvalidCerts(accept: bool): TlsConfig;
}

export class TlsConnector {
    config: TlsConfig,
    fn new(config: TlsConfig): TlsConnector;
    fn dummy(): TlsConnector;
    fn nativeTls(): TlsConnector;
    fn rustls(): TlsConnector;
    fn rustlsWithRoots(src: RootCertSource): TlsConnector;
    fn openSsl(): TlsConnector;
    fn asyncTls(): TlsConnector;
    fn backend(): TlsBackend;
    fn isEnabled(): bool;
    fn wrapStream(socket: MemoryTransport, domain_name: &[]u8, mode: Mode): !MaybeTlsStream;
}

export class TlsClientHandshake {
    tls_backend: TlsBackend,
    server_name: &[]u8,
    handshake: MidClientHandshake,
    fn deinit(_: auto);
    fn isTls(): bool;
}

export fn clientAsyncTlsWithConnectorAndConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export fn clientAsyncTls(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport): !TlsClientHandshake;
export fn clientAsyncTlsWithConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, config: WebSocketConfig?): !TlsClientHandshake;
export fn clientAsyncTlsWithConnector(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?): !TlsClientHandshake;
export class TokioAdapter {
    inner: MemoryTransport,
    shutdown_called: bool,
    fn new(inner: MemoryTransport): TokioAdapter;
    fn deinit(_: auto);
    fn intoInner(): MemoryTransport;
    fn getMut(_: auto): &mut MemoryTransport;
    fn pollRead(_: auto, cx: &mut TaskContext, buf: []u8): PollSize;
    fn pollReadBuf(_: auto, cx: &mut TaskContext, read_buf: &mut ReadBuf): PollUnit;
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollShutdown(_: auto, cx: &mut TaskContext): PollUnit;
}

export class TokioConnectEndpoint {
    host: &[]u8,
    port: u16,
    is_tls: bool,
    tls_backend: TlsBackend,
}

export fn tokioResolveEndpoint(uri: &[]u8, connector: TlsConnector?): !TokioConnectEndpoint;
export fn tokioClientAsync(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter): !MidClientHandshake;
export fn tokioClientAsyncWithConfig(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter, config: WebSocketConfig?): !MidClientHandshake;
export fn tokioAcceptAsync(alloc: std.mem.Allocator, stream: TokioAdapter): MidServerHandshake;
export fn tokioAcceptAsyncWithConfig(alloc: std.mem.Allocator, stream: TokioAdapter, config: WebSocketConfig?): MidServerHandshake;
export fn tokioAcceptHdrAsync(alloc: std.mem.Allocator, stream: TokioAdapter, callback: HeaderCallback): MidServerHandshake;
export fn tokioAcceptHdrAsyncWithConfig(alloc: std.mem.Allocator, stream: TokioAdapter, callback: HeaderCallback, config: WebSocketConfig?): MidServerHandshake;
export fn tokioClientAsyncTls(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter): !TlsClientHandshake;
export fn tokioClientAsyncTlsWithConfig(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter, config: WebSocketConfig?): !TlsClientHandshake;
export fn tokioClientAsyncTlsWithConnector(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter, connector: TlsConnector?): !TlsClientHandshake;
export fn tokioClientAsyncTlsWithConnectorAndConfig(alloc: std.mem.Allocator, uri: &[]u8, stream: TokioAdapter, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export fn tokioConnectAsyncWithTransport(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export class AsyncStdEndpoint {
    host: &[]u8,
    port: u16,
    is_tls: bool,
    tls_backend: TlsBackend,
}

export fn asyncStdResolveEndpoint(uri: &[]u8, connector: TlsConnector?): !AsyncStdEndpoint;
export fn asyncStdClientAsyncTls(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport): !TlsClientHandshake;
export fn asyncStdClientAsyncTlsWithConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, config: WebSocketConfig?): !TlsClientHandshake;
export fn asyncStdClientAsyncTlsWithConnector(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?): !TlsClientHandshake;
export fn asyncStdClientAsyncTlsWithConnectorAndConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export fn asyncStdConnectAsyncWithTransport(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export class SmolEndpoint {
    host: &[]u8,
    port: u16,
    is_tls: bool,
    tls_backend: TlsBackend,
}

export fn smolResolveEndpoint(uri: &[]u8, connector: TlsConnector?): !SmolEndpoint;
export fn smolClientAsyncTls(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport): !TlsClientHandshake;
export fn smolClientAsyncTlsWithConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, config: WebSocketConfig?): !TlsClientHandshake;
export fn smolClientAsyncTlsWithConnector(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?): !TlsClientHandshake;
export fn smolClientAsyncTlsWithConnectorAndConfig(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export fn smolConnectAsyncWithTransport(alloc: std.mem.Allocator, uri: &[]u8, transport: MemoryTransport, connector: TlsConnector?, config: WebSocketConfig?): !TlsClientHandshake;
export enum GioErrorKind {
    NotFound = 0,
    PermissionDenied = 1,
    ConnectionRefused = 2,
    TimedOut = 3,
    WouldBlock = 4,
    BrokenPipe = 5,
    InvalidInput = 6,
    Other = 7
}

export class GioError {
    kind: GioErrorKind,
    message: &[]u8,
    fn new(kind: GioErrorKind, message: &[]u8): GioError;
}

export fn toStdIoError(err_val: GioError): IoError;
export class GioNetworkAddress {
    host: &[]u8,
    port: u16,
    fn new(host: &[]u8, p: u16): GioNetworkAddress;
}

export class GioSocketClient {
    tls_enabled: bool,
    fn new(): GioSocketClient;
    fn setTls(_: auto, enabled: bool);
    fn isTls(): bool;
}

export class IOStreamAsyncReadWrite {
    inner: MemoryTransport,
    pollable_input: bool,
    pollable_output: bool,
    fn new(transport: MemoryTransport, pollable_in: bool, pollable_out: bool): !IOStreamAsyncReadWrite;
    fn deinit(_: auto);
    fn intoInner(): MemoryTransport;
    fn pollRead(_: auto, cx: &mut TaskContext, buf: []u8): PollSize;
    fn pollWrite(_: auto, cx: &mut TaskContext, buf: &[]u8): PollSize;
    fn pollFlush(_: auto, cx: &mut TaskContext): PollUnit;
    fn pollClose(_: auto, cx: &mut TaskContext): PollUnit;
}

export class GioConnectPlan {
    client: GioSocketClient,
    address: GioNetworkAddress,
}

export fn gioPlanConnect(uri: &[]u8): !GioConnectPlan;
export fn gioConnectAsyncWithConfig(alloc: std.mem.Allocator, uri: &[]u8, stream: IOStreamAsyncReadWrite, config: WebSocketConfig?): !MidClientHandshake;
export fn gioConnectAsync(alloc: std.mem.Allocator, uri: &[]u8, stream: IOStreamAsyncReadWrite): !MidClientHandshake;
export fn gioAcceptAsync(alloc: std.mem.Allocator, stream: IOStreamAsyncReadWrite): MidServerHandshake;
export fn gioAcceptAsyncWithConfig(alloc: std.mem.Allocator, stream: IOStreamAsyncReadWrite, config: WebSocketConfig?): MidServerHandshake;
export fn gioAcceptHdrAsync(alloc: std.mem.Allocator, stream: IOStreamAsyncReadWrite, callback: HeaderCallback): MidServerHandshake;
export fn gioAcceptHdrAsyncWithConfig(alloc: std.mem.Allocator, stream: IOStreamAsyncReadWrite, callback: HeaderCallback, config: WebSocketConfig?): MidServerHandshake;
