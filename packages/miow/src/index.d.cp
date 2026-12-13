// Type definitions for CP

export class Guid {
    data1: u32,
    data2: u16,
    data3: u16,
    data4: [8]u8,
    fn eql(other: Guid): bool;
}

export enum MiowErrorKind {
    None,
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    NotConnected,
    AddrInUse,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    InvalidInput,
    TimedOut,
    Interrupted,
    OutOfMemory,
    Other
}

export class MiowError {
    kind: MiowErrorKind,
    os_code: i32,
    message: &[]u8,
    fn ok(): MiowError;
    fn fromOsError(code: i32): MiowError;
    fn invalidInput(msg: &[]u8): MiowError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn rawOsError(): i32?;
    fn isPending(): bool;
    fn isTimeout(): bool;
}

export class DurationSpec {
    secs: u64,
    nanos: u32,
    fn fromSecs(s: u64): DurationSpec;
    fn fromMillis(ms: u64): DurationSpec;
    fn new(secs: u64, nanos: u32): DurationSpec;
    fn subsecMillis(): u32;
}

export fn dur2ms(dur_opt: DurationSpec?): u32;
export fn cvtBool(ret: WinBool, last_err: i32): MiowError;
export class OverlappedCountResult {
    err: MiowError,
    bytes: usize?,
    fn immediate(n: usize): OverlappedCountResult;
    fn pending(): OverlappedCountResult;
    fn failed(e: MiowError): OverlappedCountResult;
    fn isOk(): bool;
    fn isPending(): bool;
}

export class IoCountResult {
    err: MiowError,
    bytes: usize,
    fn ok(n: usize): IoCountResult;
    fn failed(e: MiowError): IoCountResult;
    fn isOk(): bool;
}

export fn cvtSocket(ret: i32, size: u32, last_err: i32): OverlappedCountResult;
export fn setFlagBits(slot: &mut u32, on: bool, val: u32);
export class RawOverlapped {
    internal: usize,
    internal_high: usize,
    offset: u32,
    offset_high: u32,
    h_event: usize,
    fn zero(): RawOverlapped;
    fn offset64(): u64;
    fn setOffset64(_: auto, value: u64);
}

export enum OverlappedState {
    Idle,
    Pending,
    Completed,
    Failed,
    Cancelled
}

export class Overlapped {
    raw_data: RawOverlapped,
    state: OverlappedState,
    bytes_transferred: usize,
    flags: u32,
    error_code: i32,
    auto_reset_event: bool,
    event_signaled: bool,
    fn zero(): Overlapped;
    fn initializeWithAutoresetEvent(): Overlapped;
    fn raw(): usize;
    fn rawStruct(): RawOverlapped;
    fn setOffset(_: auto, offset_val: u64);
    fn offset(): u64;
    fn setEvent(_: auto, event_handle: usize);
    fn event(): usize;
    fn internal(): usize;
    fn internalHigh(): usize;
    fn markPending(_: auto);
    fn markCompleted(_: auto, bytes: usize, op_flags: u32);
    fn markFailed(_: auto, code: i32);
    fn markCancelled(_: auto);
    fn consumeEventSignal(_: auto): bool;
    fn resetState(_: auto);
    fn isIdle(): bool;
    fn isPending(): bool;
    fn isCompleted(): bool;
    fn isFailed(): bool;
    fn lastError(): MiowError;
}

export class WsaBuf {
    len: u32,
    buf_ptr: usize,
    fn fromSlice(slice: &[]u8): WsaBuf;
    fn fromMutSlice(slice: []u8): WsaBuf;
    fn isEmpty(): bool;
}

export fn allocHandle(): usize;
export class HandleOverlappedResult {
    err: MiowError,
    bytes: usize,
    fn ok(n: usize): HandleOverlappedResult;
    fn failed(e: MiowError): HandleOverlappedResult;
    fn isOk(): bool;
}

export class Handle {
    raw_handle: usize,
    closed: bool,
    alloc: std.mem.Allocator?,
    read_buf: std.ArrayList(u8),
    read_pos: usize,
    write_buf: std.ArrayList(u8),
    read_offset: u64,
    write_offset: u64,
    fn new(handle: usize): Handle;
    fn newBuffered(alloc: std.mem.Allocator): Handle;
    fn deinit(_: auto);
    fn raw(): usize;
    fn intoRaw(_: auto): usize;
    fn isValid(): bool;
    fn close(_: auto);
    fn feedReadable(_: auto, data: &[]u8): MiowError;
    fn readableLen(): usize;
    fn writtenBytes(): &[]u8;
    fn clearWritten(_: auto);
    fn write(_: auto, buf: &[]u8): IoCountResult;
    fn read(_: auto, buf: []u8): IoCountResult;
    fn readOverlapped(_: auto, buf: []u8, overlapped: &mut Overlapped): OverlappedCountResult;
    fn readOverlappedWait(_: auto, buf: []u8, overlapped: &mut Overlapped): IoCountResult;
    fn readOverlappedHelper(_: auto, buf: []u8, overlapped: &mut Overlapped, wait: i32): OverlappedCountResult;
    fn writeOverlapped(_: auto, buf: &[]u8, overlapped: &mut Overlapped): OverlappedCountResult;
    fn writeOverlappedWait(_: auto, buf: &[]u8, overlapped: &mut Overlapped): IoCountResult;
    fn writeOverlappedHelper(_: auto, buf: &[]u8, overlapped: &mut Overlapped, wait: i32): OverlappedCountResult;
    fn getOverlappedResult(overlapped: &mut Overlapped, wait: i32): HandleOverlappedResult;
}

export class OverlappedEntry {
    lp_completion_key: usize,
    lp_overlapped: usize,
    internal: usize,
    dw_number_of_bytes_transferred: u32,
    fn zero(): OverlappedEntry;
}

export class CompletionStatus {
    inner: OverlappedEntry,
    fn new(bytes: u32, key: usize, ov_ptr: usize): CompletionStatus;
    fn fromEntry(raw_entry: OverlappedEntry): CompletionStatus;
    fn zero(): CompletionStatus;
    fn bytesTransferred(): u32;
    fn token(): usize;
    fn overlapped(): usize;
    fn entry(): OverlappedEntry;
    fn internal(): usize;
    fn isZero(): bool;
}

export class PortAssociation {
    raw_id: usize,
    token: usize,
    is_socket: bool,
}

export class CompletionGetResult {
    err: MiowError,
    status: CompletionStatus,
    fn ok(status: CompletionStatus): CompletionGetResult;
    fn failed(err: MiowError): CompletionGetResult;
    fn isOk(): bool;
}

export class CompletionGetManyResult {
    err: MiowError,
    count: usize,
    fn ok(count: usize): CompletionGetManyResult;
    fn failed(err: MiowError): CompletionGetManyResult;
    fn isOk(): bool;
}

export class CompletionPort {
    handle: Handle,
    alloc: std.mem.Allocator,
    concurrency_threads: u32,
    associations: std.ArrayList(PortAssociation),
    queue: std.ArrayList(CompletionStatus),
    queue_head: usize,
    total_posted: u64,
    total_dequeued: u64,
    fn new(alloc: std.mem.Allocator, threads: u32): CompletionPort;
    fn fromRawHandle(alloc: std.mem.Allocator, raw_handle: usize, threads: u32): CompletionPort;
    fn deinit(_: auto);
    fn asRawHandle(): usize;
    fn intoRawHandle(_: auto): usize;
    fn concurrency(): u32;
    fn addHandle(_: auto, key: usize, raw_handle: usize): MiowError;
    fn addSocket(_: auto, key: usize, raw_socket: usize): MiowError;
    fn addEntry(_: auto, key: usize, raw_id: usize, is_socket: bool): MiowError;
    fn lookupToken(raw_id: usize): usize?;
    fn removeAssociation(_: auto, raw_id: usize): bool;
    fn associatedCount(): usize;
    fn pendingCount(): usize;
    fn post(_: auto, status: CompletionStatus): MiowError;
    fn postForHandle(_: auto, raw_id: usize, bytes: u32, ov_ptr: usize): MiowError;
    fn get(_: auto, timeout: DurationSpec?): CompletionGetResult;
    fn getMany(_: auto, list: []CompletionStatus, timeout: DurationSpec?): CompletionGetManyResult;
    fn close(_: auto);
    fn compactQueue(_: auto);
}

export class Ipv4Addr {
    octets: [4]u8,
    fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn localhost(): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn eql(other: Ipv4Addr): bool;
}

export class Ipv6Addr {
    octets: [16]u8,
    fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn fromOctets(raw: [16]u8): Ipv6Addr;
    fn localhost(): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn segment(idx: usize): u16;
    fn eql(other: Ipv6Addr): bool;
}

export class SocketAddrV4 {
    ip: Ipv4Addr,
    port: u16,
    fn new(ip: Ipv4Addr, port: u16): SocketAddrV4;
    fn eql(other: SocketAddrV4): bool;
}

export class SocketAddrV6 {
    ip: Ipv6Addr,
    port: u16,
    flowinfo: u32,
    scope_id: u32,
    fn new(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6;
    fn eql(other: SocketAddrV6): bool;
}

export enum SocketAddrKind {
    V4,
    V6
}

export class SocketAddr {
    kind: SocketAddrKind,
    v4: SocketAddrV4,
    v6: SocketAddrV6,
    fn fromV4(a: SocketAddrV4): SocketAddr;
    fn fromV6(a: SocketAddrV6): SocketAddr;
    fn isIpv4(): bool;
    fn isIpv6(): bool;
    fn port(): u16;
    fn eql(other: SocketAddr): bool;
}

export class SocketAddrCRepr {
    bytes: [28]u8,
    len: i32,
    fn asSlice(): &[]u8;
}

export fn socketAddrToRepr(addr: SocketAddr): SocketAddrCRepr;
export fn bytesToSocketAddr(raw: &[]u8, len: i32): SocketAddr?;
export class SocketAddrBuf {
    buf: [128]u8,
    len: i32,
    fn new(): SocketAddrBuf;
    fn defaultBuf(): SocketAddrBuf;
    fn writeAddr(_: auto, addr: SocketAddr);
    fn toSocketAddr(): SocketAddr?;
    fn rawBytes(): &[]u8;
}

export class AcceptAddrs {
    local_addr: SocketAddr?,
    remote_addr: SocketAddr?,
    fn local(): SocketAddr?;
    fn remote(): SocketAddr?;
}

export class AcceptAddrsBuf {
    local_buf: [128]u8,
    pad1: [16]u8,
    remote_buf: [128]u8,
    pad2: [16]u8,
    local_len: i32,
    remote_len: i32,
    fn new(): AcceptAddrsBuf;
    fn localAddrStride(): u32;
    fn remoteAddrStride(): u32;
    fn setAddrs(_: auto, local: SocketAddr, remote: SocketAddr);
    fn parse(): AcceptAddrs;
}

export class WsaExtension {
    guid: Guid,
    cached_ptr: usize,
    fn connectEx(): WsaExtension;
    fn acceptEx(): WsaExtension;
    fn getAcceptExSockaddrs(): WsaExtension;
    fn resolve(_: auto, raw_socket: usize): usize;
}

export class OverlappedSocketResult {
    err: MiowError,
    bytes: usize,
    flags: u32,
    fn ok(bytes: usize, flags: u32): OverlappedSocketResult;
    fn failed(err: MiowError): OverlappedSocketResult;
    fn isOk(): bool;
}

export class AcceptOverlappedResult {
    err: MiowError,
    completed_immediately: bool,
    fn immediate(): AcceptOverlappedResult;
    fn pending(): AcceptOverlappedResult;
    fn failed(err: MiowError): AcceptOverlappedResult;
    fn isOk(): bool;
}

export fn socketOverlappedResult(raw_socket: usize, overlapped: &mut Overlapped): OverlappedSocketResult;
export class MiowTcpStream {
    raw_socket: usize,
    alloc: std.mem.Allocator,
    local_addr: SocketAddr?,
    peer_addr: SocketAddr?,
    connected: bool,
    connect_context_updated: bool,
    rx_buf: std.ArrayList(u8),
    rx_pos: usize,
    tx_buf: std.ArrayList(u8),
    fn new(alloc: std.mem.Allocator): MiowTcpStream;
    fn deinit(_: auto);
    fn asRawSocket(): usize;
    fn localAddr(): SocketAddr?;
    fn peerAddr(): SocketAddr?;
    fn outgoingBytes(): &[]u8;
    fn bind(_: auto, addr: SocketAddr): MiowError;
    fn injectIncoming(_: auto, data: &[]u8): MiowError;
    fn readOverlapped(_: auto, buf: []u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn writeOverlapped(_: auto, buf: &[]u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn connectOverlapped(_: auto, addr: SocketAddr, init_buf: &[]u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn connectComplete(_: auto): MiowError;
    fn result(overlapped: &mut Overlapped): OverlappedSocketResult;
}

export class MiowTcpListener {
    raw_socket: usize,
    alloc: std.mem.Allocator,
    local_addr: SocketAddr,
    pending_peers: std.ArrayList(SocketAddr),
    peer_head: usize,
    fn bind(alloc: std.mem.Allocator, addr: SocketAddr): MiowTcpListener;
    fn deinit(_: auto);
    fn asRawSocket(): usize;
    fn localAddr(): SocketAddr;
    fn enqueueIncoming(_: auto, remote_addr: SocketAddr): MiowError;
    fn acceptOverlapped(_: auto, socket: &mut MiowTcpStream, addrs: &mut AcceptAddrsBuf, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): AcceptOverlappedResult;
    fn acceptComplete(socket: &mut MiowTcpStream): MiowError;
    fn result(overlapped: &mut Overlapped): OverlappedSocketResult;
}

export class UdpDatagram {
    addr: SocketAddr,
    data: []u8,
}

export class MiowUdpSocket {
    raw_socket: usize,
    alloc: std.mem.Allocator,
    local_addr: SocketAddr,
    connected_peer: SocketAddr?,
    rx_queue: std.ArrayList(UdpDatagram),
    rx_head: usize,
    tx_queue: std.ArrayList(UdpDatagram),
    fn bind(alloc: std.mem.Allocator, addr: SocketAddr): MiowUdpSocket;
    fn deinit(_: auto);
    fn asRawSocket(): usize;
    fn localAddr(): SocketAddr;
    fn sentCount(): usize;
    fn connect(_: auto, peer: SocketAddr): MiowError;
    fn enqueueDatagram(_: auto, from_addr: SocketAddr, payload: &[]u8): MiowError;
    fn recvFromOverlapped(_: auto, buf: []u8, addr_buf: &mut SocketAddrBuf, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn recvOverlapped(_: auto, buf: []u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn sendToOverlapped(_: auto, buf: &[]u8, target_addr: SocketAddr, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn sendOverlapped(_: auto, buf: &[]u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn result(overlapped: &mut Overlapped): OverlappedSocketResult;
}

export enum PipeMode {
    Byte,
    Message
}

export enum PipeState {
    Listening,
    Connected,
    Disconnected,
    Closed
}

export class SecurityAttributes {
    n_length: u32,
    lp_security_descriptor: usize,
    b_inherit_handle: i32,
    fn defaultAttrs(): SecurityAttributes;
}

export class AnonPipeChannel {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8),
    read_pos: usize,
    buffer_size: u32,
    write_closed: bool,
    read_closed: bool,
}

export class AnonRead {
    handle: Handle,
    channel: &mut AnonPipeChannel,
    fn read(_: auto, buf: []u8): IoCountResult;
    fn asRawHandle(): usize;
    fn intoRawHandle(_: auto): usize;
    fn close(_: auto);
}

export class AnonWrite {
    handle: Handle,
    channel: &mut AnonPipeChannel,
    fn write(_: auto, buf: &[]u8): IoCountResult;
    fn flush(): MiowError;
    fn asRawHandle(): usize;
    fn intoRawHandle(_: auto): usize;
    fn close(_: auto);
}

export class AnonPipePair {
    reader: AnonRead,
    writer: AnonWrite,
    channel: &mut AnonPipeChannel,
    fn deinit(_: auto);
}

export fn anonymous(alloc: std.mem.Allocator, buffer_size: u32): !AnonPipePair;
export fn encodePipeNameUtf16(alloc: std.mem.Allocator, addr: &[]u8): !std.ArrayList(u16);
export class PipeConnectResult {
    err: MiowError,
    connected_immediately: bool,
    fn immediate(): PipeConnectResult;
    fn pending(): PipeConnectResult;
    fn failed(err: MiowError): PipeConnectResult;
    fn isOk(): bool;
}

export class NamedPipeCreateResult {
    err: MiowError,
    pipe: NamedPipe?,
    fn isOk(): bool;
}

export class NamedPipe {
    handle: Handle,
    alloc: std.mem.Allocator,
    name_utf8: []u8,
    open_mode: u32,
    pipe_mode: u32,
    max_instances: u32,
    out_buffer_size: u32,
    in_buffer_size: u32,
    state: PipeState,
    client_waiting: bool,
    threadlocal_ov: Overlapped,
    fn new(alloc: std.mem.Allocator, addr: &[]u8): NamedPipeCreateResult;
    fn wait(addr: &[]u8, timeout: DurationSpec?): MiowError;
    fn deinit(_: auto);
    fn asRawHandle(): usize;
    fn intoRawHandle(_: auto): usize;
    fn name(): &[]u8;
    fn acceptClientArrival(_: auto);
    fn drainToClient(): &[]u8;
    fn connect(_: auto): MiowError;
    fn connectOverlapped(_: auto, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): PipeConnectResult;
    fn disconnect(_: auto): MiowError;
    fn feedFromClient(_: auto, data: &[]u8): MiowError;
    fn read(_: auto, buf: []u8): IoCountResult;
    fn write(_: auto, buf: &[]u8): IoCountResult;
    fn flush(): MiowError;
    fn readOverlapped(_: auto, buf: []u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn writeOverlapped(_: auto, buf: &[]u8, overlapped: &mut Overlapped, port: (&mut CompletionPort)?): OverlappedCountResult;
    fn result(overlapped: &mut Overlapped): HandleOverlappedResult;
}

export class NamedPipeBuilder {
    alloc: std.mem.Allocator,
    name_utf8: &[]u8,
    name_utf16: std.ArrayList(u16),
    dw_open_mode: u32,
    dw_pipe_mode: u32,
    n_max_instances: u32,
    n_out_buffer_size: u32,
    n_in_buffer_size: u32,
    n_default_timeout: u32,
    fn new(alloc: std.mem.Allocator, addr: &[]u8): NamedPipeBuilder;
    fn deinit(_: auto);
    fn inbound(_: auto, allowed: bool): &mut NamedPipeBuilder;
    fn outbound(_: auto, allowed: bool): &mut NamedPipeBuilder;
    fn first(_: auto, is_first: bool): &mut NamedPipeBuilder;
    fn acceptRemote(_: auto, accept: bool): &mut NamedPipeBuilder;
    fn maxInstances(_: auto, instances: u8): &mut NamedPipeBuilder;
    fn outBufferSize(_: auto, buffer: u32): &mut NamedPipeBuilder;
    fn inBufferSize(_: auto, buffer: u32): &mut NamedPipeBuilder;
    fn defaultTimeout(_: auto, ms: u32): &mut NamedPipeBuilder;
    fn pipeMode(_: auto, mode: PipeMode): &mut NamedPipeBuilder;
    fn create(_: auto): NamedPipeCreateResult;
    fn withSecurityAttributes(_: auto, attrs: SecurityAttributes?): NamedPipeCreateResult;
}

