// Type definitions for CP

export class SocketAddr {
    addr: SockAddrUn,
    len: usize,
    fn unnamed(): SocketAddr;
    fn fromPath(path: &[]u8): !SocketAddr;
    fn fromAbstract(name: &[]u8): !SocketAddr;
    fn fromSockaddrUn(raw: SockAddrUn, raw_len: usize): !SocketAddr;
    fn kind(): AddressKind;
    fn isUnnamed(): bool;
    fn asPathname(_: auto): (&[]u8)?;
    fn asAbstractNamespace(_: auto): (&[]u8)?;
    fn eql(other: SocketAddr): bool;
    fn toBytes(): [SOCKADDR_UN_SIZE]u8;
    fn formatDebug(allocator: std.mem.Allocator): ![]u8;
}

export fn formatAsciiEscaped(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn normalizeSocketPath(allocator: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export fn isMinusOne(code: c_int): bool;
export fn cvt(code: c_int): !c_int;
export fn cvtZero(code: c_int): !c_int;
import { AF_UNIX, Shutdown, SockAddrUn, SocketAddr, UNIX_PATH_MAX, UdsError } from "./addr.cp";
export fn mapWsaError(code: u32): UdsError;
export class Duration {
    secs: u64,
    nanos: u32,
    fn fromSecs(s: u64): Duration;
    fn fromMillis(ms: u64): Duration;
    fn zero(): Duration;
    fn isZero(): bool;
    fn asMillis(): u64;
    fn eql(other: Duration): bool;
}

export fn dur2timeout(dur: Duration): u32;
export fn timeout2dur(ms: u32): Duration?;
export class WsaSubsystem {
    initialized: bool,
    major_version: u8,
    minor_version: u8,
    active_sockets: usize,
    fn init(): WsaSubsystem;
    fn startup(_: auto);
    fn registerSocket(_: auto): !void;
    fn unregisterSocket(_: auto);
    fn cleanup(_: auto);
}

export fn initWsa();
export fn isWsaInitialized(): bool;
export class SocketOptions {
    read_timeout_ms: u32,
    write_timeout_ms: u32,
    nonblocking: bool,
    recv_buf_size: u32,
    send_buf_size: u32,
    linger_enabled: bool,
    linger_secs: u16,
    inherit_handle: bool,
    pending_error: u32,
    fn defaults(): SocketOptions;
    fn setReadTimeout(_: auto, dur: Duration?): !void;
    fn setWriteTimeout(_: auto, dur: Duration?): !void;
    fn readTimeout(): Duration?;
    fn writeTimeout(): Duration?;
    fn takeError(_: auto): u32;
}

export class StreamChannel {
    buf: std.ArrayList(u8),
    read_pos: usize,
    closed_write: bool,
    closed_read: bool,
    fn init(): StreamChannel;
    fn write(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn available(): usize;
    fn peek(dst: []u8): usize;
    fn read(_: auto, dst: []u8): usize;
    fn shutdownWrite(_: auto);
    fn shutdownRead(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Socket {
    raw_fd: isize,
    local_addr: SocketAddr,
    peer_addr: SocketAddr?,
    options: SocketOptions,
    is_listening: bool,
    is_connected: bool,
    is_closed: bool,
    shutdown_read: bool,
    shutdown_write: bool,
    rx: StreamChannel,
    tx: StreamChannel,
    fn new(raw_fd: isize): Socket;
    fn asRawSocket(): isize;
    fn bind(_: auto, addr: SocketAddr): !void;
    fn listen(_: auto, backlog: c_int): !void;
    fn connect(_: auto, addr: SocketAddr): !void;
    fn setReadTimeout(_: auto, dur: Duration?): !void;
    fn setWriteTimeout(_: auto, dur: Duration?): !void;
    fn readTimeout(): !Duration?;
    fn writeTimeout(): !Duration?;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn isNonblocking(): bool;
    fn takeError(_: auto): !UdsError?;
    fn setSockOptInt(_: auto, level: c_int, optname: c_int, val: u32): !void;
    fn getSockOptInt(level: c_int, optname: c_int): !u32;
    fn shutdown(_: auto, how: Shutdown): !void;
    fn write(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn recv(_: auto, dst: []u8): !usize;
    fn peek(dst: []u8): !usize;
    fn injectIncoming(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn drainOutgoing(_: auto, dst: []u8): usize;
    fn duplicate(new_fd: isize): !Socket;
    fn close(_: auto, allocator: std.mem.Allocator);
}

import { Shutdown, SocketAddr, UdsError } from "./addr.cp";
import { Duration, Socket, initWsa } from "./socket.cp";
export fn allocSyntheticFd(): isize;
export class UnixStream {
    inner: Socket,
    fn connect(path: &[]u8): !UnixStream;
    fn connectAddr(addr: SocketAddr): !UnixStream;
    fn pair(): ![2]UnixStream;
    fn fromSocket(sock: Socket): UnixStream;
    fn tryClone(): !UnixStream;
    fn localAddr(): !SocketAddr;
    fn peerAddr(): !SocketAddr;
    fn setReadTimeout(_: auto, timeout: Duration?): !void;
    fn setWriteTimeout(_: auto, timeout: Duration?): !void;
    fn readTimeout(): !Duration?;
    fn writeTimeout(): !Duration?;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn takeError(_: auto): !UdsError?;
    fn shutdown(_: auto, how: Shutdown): !void;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn peek(buf: []u8): !usize;
    fn write(_: auto, allocator: std.mem.Allocator, data: &[]u8): !usize;
    fn writeAll(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn flush(_: auto): !void;
    fn asRawSocket(): isize;
    fn close(_: auto, allocator: std.mem.Allocator);
}

export fn pumpPair(allocator: std.mem.Allocator, src: &mut UnixStream, dst: &mut UnixStream): !usize;
export class PendingConnection {
    stream: UnixStream,
    peer_addr: SocketAddr,
}

export class UnixListener {
    inner: Socket,
    backlog: std.ArrayList(PendingConnection),
    fn bind(path: &[]u8): !UnixListener;
    fn bindAddr(addr: SocketAddr): !UnixListener;
    fn enqueueClient(_: auto, allocator: std.mem.Allocator, peer_addr: SocketAddr): !void;
    fn accept(_: auto): !PendingConnection;
    fn pendingCount(): usize;
    fn tryClone(): !UnixListener;
    fn localAddr(): !SocketAddr;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn takeError(_: auto): !UdsError?;
    fn incoming(_: auto): Incoming;
    fn asRawSocket(): isize;
    fn close(_: auto, allocator: std.mem.Allocator);
}

export class Incoming {
    listener: &mut UnixListener,
    fn next(_: auto): !UnixStream?;
}

export class LocalUdsRegistry {
    bound_paths: std.ArrayList([]u8),
    fn init(): LocalUdsRegistry;
    fn registerPath(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn unregisterPath(_: auto, allocator: std.mem.Allocator, path: &[]u8): bool;
    fn isBound(path: &[]u8): bool;
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { AF_UNIX, SOCKADDR_UN_SIZE, SockAddrUn, SocketAddr, UdsError } from "./addr.cp";
import { WSA_IO_PENDING } from "./socket.cp";
import { UnixListener, UnixStream } from "./net.cp";
export class Overlapped {
    internal: usize,
    internal_high: usize,
    offset: u32,
    offset_high: u32,
    h_event: usize,
    completed: bool,
    bytes_transferred: usize,
    status_code: u32,
    fn zeroed(): Overlapped;
    fn markCompleted(_: auto, bytes: usize);
    fn markPending(_: auto);
    fn isPending(): bool;
}

export class WsaBuf {
    len: u32,
    data: &[]u8,
    fn fromSlice(slice: &[]u8): WsaBuf;
}

export class OverlappedResult {
    immediate_bytes: usize?,
    fn completed(n: usize): OverlappedResult;
    fn pending(): OverlappedResult;
    fn isImmediate(): bool;
    fn isPending(): bool;
}

export class AcceptAddrs {
    local_addr: SocketAddr,
    remote_addr: SocketAddr,
    fn local(): SocketAddr;
    fn remote(): SocketAddr;
}

export class AcceptAddrsBuf {
    storage: [ACCEPT_ADDRS_TOTAL_SIZE]u8,
    local_len: usize,
    remote_len: usize,
    populated: bool,
    fn new(): AcceptAddrsBuf;
    fn writeAddrs(_: auto, local: SocketAddr, remote: SocketAddr);
    fn parse(): !AcceptAddrs;
    fn totalCapacity(): usize;
}

export class WsaExtensionTable {
    has_accept_ex: bool,
    has_connect_ex: bool,
    has_get_accept_ex_sockaddrs: bool,
    fn resolve(): WsaExtensionTable;
    fn supportsGuid(guid: Guid): bool;
}

export fn readOverlapped(stream: &mut UnixStream, buf: []u8, overlapped: &mut Overlapped): !OverlappedResult;
export fn writeOverlapped(stream: &mut UnixStream, allocator: std.mem.Allocator, data: &[]u8, overlapped: &mut Overlapped): !OverlappedResult;
export fn connectOverlapped(stream: &mut UnixStream, addr: SocketAddr, initial_data: &[]u8, allocator: std.mem.Allocator, overlapped: &mut Overlapped): !OverlappedResult;
export fn connectComplete(stream: &mut UnixStream): !void;
export fn acceptOverlapped(listener: &mut UnixListener, accept_socket: &mut UnixStream, addrs_buf: &mut AcceptAddrsBuf, overlapped: &mut Overlapped): !bool;
export fn acceptComplete(listener: &mut UnixListener, accept_socket: &mut UnixStream): !void;
export fn cvtOverlapped(rc: c_int, bytes_transferred: u32, last_wsa_err: u32): !OverlappedResult;
export fn validateAcceptBufSize(buf_len: usize): !void;
import { SocketAddr, UdsError } from "./addr.cp";
import { UnixStream } from "./net.cp";
import { Overlapped, WsaBuf } from "./ext.cp";
export class CompletionPacket {
    completion_key: usize,
    bytes_transferred: usize,
    status_code: u32,
    operation_id: u64,
    is_error: bool,
    fn success(key: usize, op_id: u64, bytes: usize): CompletionPacket;
    fn failure(key: usize, op_id: u64, code: u32): CompletionPacket;
    fn succeeded(): bool;
}

export class IocpQueue {
    packets: std.ArrayList(CompletionPacket),
    max_concurrency: u32,
    total_posted: u64,
    total_dequeued: u64,
    closed: bool,
    fn create(max_concurrency: u32): IocpQueue;
    fn post(_: auto, allocator: std.mem.Allocator, pkt: CompletionPacket): !void;
    fn postOverlapped(_: auto, allocator: std.mem.Allocator, key: usize, op_id: u64, ov: Overlapped): !void;
    fn poll(_: auto): CompletionPacket?;
    fn pollBatch(_: auto, dst: []CompletionPacket): usize;
    fn pendingCount(): usize;
    fn close(_: auto, allocator: std.mem.Allocator);
}

export class ScatterGatherWriter {
    buffers: std.ArrayList(WsaBuf),
    total_bytes_queued: usize,
    fn init(): ScatterGatherWriter;
    fn pushSlice(_: auto, allocator: std.mem.Allocator, slice: &[]u8): !void;
    fn sendTo(_: auto, allocator: std.mem.Allocator, stream: &mut UnixStream): !usize;
    fn bufferCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SocketMetrics {
    bytes_sent: u64,
    bytes_received: u64,
    send_ops: u64,
    recv_ops: u64,
    would_block_events: u64,
    overlapped_pending_events: u64,
    fn zero(): SocketMetrics;
    fn recordSend(_: auto, bytes: usize);
    fn recordRecv(_: auto, bytes: usize);
    fn recordWouldBlock(_: auto);
    fn recordOverlappedPending(_: auto);
    fn totalBytes(): u64;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export class PeerProcessInfo {
    pid: u32,
    has_pid: bool,
    remote_addr: SocketAddr,
    fn unknown(): PeerProcessInfo;
    fn withPid(pid: u32, remote_addr: SocketAddr): PeerProcessInfo;
    fn isKnown(): bool;
}

export fn validateWindowsUdsPath(path: &[]u8): !void;
export fn buildSocketAddrInDir(allocator: std.mem.Allocator, dir: &[]u8, file_name: &[]u8): !SocketAddr;
export fn writeLengthPrefixedFrame(allocator: std.mem.Allocator, stream: &mut UnixStream, payload: &[]u8): !usize;
export fn readLengthPrefixedFrame(allocator: std.mem.Allocator, stream: &mut UnixStream, max_frame_len: usize): ![]u8;
export fn scatterRead(stream: &mut UnixStream, bufs: &[][]u8): !usize;
export fn writeNullTerminatedMessage(allocator: std.mem.Allocator, stream: &mut UnixStream, msg: &[]u8): !usize;
