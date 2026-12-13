// Type definitions for CP

export fn rcErr(rc: usize): bool;
export fn errnoFromRc(rc: usize): i32;
export fn mapErrno(errno_val: i32): Net2Error;
export fn int2bool(n: i32): bool;
export fn int2usize(n: i32): usize;
export fn htons(v: u16): u16;
export fn ntohs(v: u16): u16;
export fn htonl(v: u32): u32;
export fn ntohl(v: u32): u32;
export enum ShutdownHow {
    Read,
    Write,
    Both
}

export class Duration {
    secs: u64,
    nanos: u32,
    fn fromSecs(s: u64): Duration;
    fn fromMillis(ms: u64): Duration;
    fn fromNanos(ns: u64): Duration;
    fn new(s: u64, ns: u32): Duration;
    fn asSecs(): u64;
    fn subsecNanos(): u32;
    fn asMillis(): u64;
    fn isZero(): bool;
    fn eql(other: Duration): bool;
}

export class SocketAddrV4 {
    ip: [4]u8,
    port: u16,
    fn new(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddrV4;
    fn localhost(port: u16): SocketAddrV4;
    fn unspecified(port: u16): SocketAddrV4;
    fn fromCapIpv4(addr: Ipv4Addr, port: u16): SocketAddrV4;
    fn toSockAddrIn(): std.posix.sockaddr.in;
    fn fromSockAddrIn(sa: std.posix.sockaddr.in): SocketAddrV4;
    fn eql(other: SocketAddrV4): bool;
}

export class SocketAddrV6 {
    ip: [16]u8,
    port: u16,
    flowinfo: u32,
    scope_id: u32,
    fn new(ip: [16]u8, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6;
    fn localhost(port: u16): SocketAddrV6;
    fn unspecified(port: u16): SocketAddrV6;
    fn fromCapIpv6(addr: Ipv6Addr, port: u16): SocketAddrV6;
    fn toSockAddrIn6(): std.posix.sockaddr.in6;
    fn fromSockAddrIn6(sa: std.posix.sockaddr.in6): SocketAddrV6;
    fn eql(other: SocketAddrV6): bool;
}

export enum SocketAddrKind {
    V4,
    V6
}

export class SocketAddr {
    kind: SocketAddrKind,
    v4_addr: SocketAddrV4,
    v6_addr: SocketAddrV6,
    fn fromV4(a: SocketAddrV4): SocketAddr;
    fn fromV6(a: SocketAddrV6): SocketAddr;
    fn v4(a: u8, b: u8, c: u8, d: u8, p: u16): SocketAddr;
    fn localhostV4(p: u16): SocketAddr;
    fn localhostV6(p: u16): SocketAddr;
    fn parse(s: &[]u8): !SocketAddr;
    fn isIpv4(): bool;
    fn isIpv6(): bool;
    fn port(): u16;
    fn eql(other: SocketAddr): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn setOptInt(fd: i32, level: i32, optname: u32, val: i32): !void;
export fn getOptInt(fd: i32, level: i32, optname: u32): !i32;
export fn setOptBool(fd: i32, level: i32, optname: u32, enabled: bool): !void;
export fn getOptBool(fd: i32, level: i32, optname: u32): !bool;
export fn setLingerOpt(fd: i32, dur: Duration?): !void;
export fn getLingerOpt(fd: i32): !Duration?;
export fn setTimeoutOpt(fd: i32, optname: u32, dur: Duration?): !void;
export fn getTimeoutOpt(fd: i32, optname: u32): !Duration?;
export fn setNonblockingFd(fd: i32, nonblocking: bool): !void;
export fn isNonblockingFd(fd: i32): !bool;
export fn dupSocketFd(fd: i32): !i32;
export fn takeSocketError(fd: i32): !i32?;
export class RecvFromResult {
    bytes_read: usize,
    peer: SocketAddr,
}

export class RawSocket {
    fd: i32,
    family: u32,
    open: bool,
    fn new(family: u32, sock_type: u32, protocol: u32): !RawSocket;
    fn newV4Stream(): !RawSocket;
    fn newV6Stream(): !RawSocket;
    fn newV4Dgram(): !RawSocket;
    fn newV6Dgram(): !RawSocket;
    fn fromRawFd(fd: i32, family: u32): RawSocket;
    fn asRawFd(): i32;
    fn isOpen(): bool;
    fn intoRawFd(_: auto): i32;
    fn bind(addr: SocketAddr): !void;
    fn listen(backlog: i32): !void;
    fn connect(addr: SocketAddr): !void;
    fn accept(): !AcceptResult;
    fn getsockname(): !SocketAddr;
    fn getpeername(): !SocketAddr;
    fn read(buf: []u8): !usize;
    fn write(data: &[]u8): !usize;
    fn writeAll(data: &[]u8): !void;
    fn recvFlags(buf: []u8, flags: u32): !usize;
    fn peek(buf: []u8): !usize;
    fn sendTo(data: &[]u8, addr: SocketAddr): !usize;
    fn recvFromFlags(buf: []u8, flags: u32): !RecvFromResult;
    fn recvFrom(buf: []u8): !RecvFromResult;
    fn peekFrom(buf: []u8): !RecvFromResult;
    fn shutdown(how: ShutdownHow): !void;
    fn tryClone(): !RawSocket;
    fn setNonblocking(nonblocking: bool): !void;
    fn isNonblocking(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
}

export class AcceptResult {
    socket: RawSocket,
    peer: SocketAddr,
}

export class TcpAcceptResult {
    stream: TcpStream,
    peer: SocketAddr,
}

export class TcpStream {
    sock: RawSocket,
    fn fromRawSocket(sock: RawSocket): TcpStream;
    fn connect(addr: SocketAddr): !TcpStream;
    fn asRawFd(): i32;
    fn localAddr(): !SocketAddr;
    fn peerAddr(): !SocketAddr;
    fn read(buf: []u8): !usize;
    fn write(data: &[]u8): !usize;
    fn writeAll(data: &[]u8): !void;
    fn peek(buf: []u8): !usize;
    fn shutdown(how: ShutdownHow): !void;
    fn tryClone(): !TcpStream;
    fn setNonblocking(nb: bool): !void;
    fn isNonblocking(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
    fn setNodelay(enabled: bool): !void;
    fn nodelay(): !bool;
    fn setKeepalive(ka_dur: Duration?): !void;
    fn keepalive(): !Duration?;
    fn setKeepaliveMs(keepalive_ms: u32?): !void;
    fn keepaliveMs(): !u32?;
    fn setLinger(dur: Duration?): !void;
    fn linger(): !Duration?;
    fn setTtl(ttl_val: u32): !void;
    fn ttl(): !u32;
    fn setReadTimeout(dur: Duration?): !void;
    fn readTimeout(): !Duration?;
    fn setWriteTimeout(dur: Duration?): !void;
    fn writeTimeout(): !Duration?;
    fn setRecvBufferSize(size: usize): !void;
    fn recvBufferSize(): !usize;
    fn setSendBufferSize(size: usize): !void;
    fn sendBufferSize(): !usize;
}

export class TcpListener {
    sock: RawSocket,
    fn fromRawSocket(sock: RawSocket): TcpListener;
    fn asRawFd(): i32;
    fn localAddr(): !SocketAddr;
    fn tryClone(): !TcpListener;
    fn setNonblocking(nb: bool): !void;
    fn isNonblocking(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
    fn accept(): !TcpAcceptResult;
    fn setTtl(ttl_val: u32): !void;
    fn ttl(): !u32;
    fn setOnlyV6(only_v6: bool): !void;
    fn onlyV6(): !bool;
}

export class TcpBuilder {
    sock: RawSocket,
    consumed: bool,
    fn newV4(): !TcpBuilder;
    fn newV6(): !TcpBuilder;
    fn asRawFd(): i32;
    fn bind(_: auto, addr: SocketAddr): !&mut TcpBuilder;
    fn listen(_: auto, backlog: i32): !TcpListener;
    fn connect(_: auto, addr: SocketAddr): !TcpStream;
    fn toTcpStream(_: auto): !TcpStream;
    fn toTcpListener(_: auto): !TcpListener;
    fn localAddr(): !SocketAddr;
    fn ttl(_: auto, ttl_val: u32): !&mut TcpBuilder;
    fn onlyV6(_: auto, only_v6: bool): !&mut TcpBuilder;
    fn reuseAddress(_: auto, reuse: bool): !&mut TcpBuilder;
    fn getReuseAddress(): !bool;
    fn reusePort(_: auto, reuse: bool): !&mut TcpBuilder;
    fn getReusePort(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
}

export class UdpSocket {
    sock: RawSocket,
    fn fromRawSocket(sock: RawSocket): UdpSocket;
    fn bind(addr: SocketAddr): !UdpSocket;
    fn asRawFd(): i32;
    fn localAddr(): !SocketAddr;
    fn connect(addr: SocketAddr): !void;
    fn send(data: &[]u8): !usize;
    fn recv(buf: []u8): !usize;
    fn sendTo(data: &[]u8, addr: SocketAddr): !usize;
    fn recvFrom(buf: []u8): !RecvFromResult;
    fn peek(buf: []u8): !usize;
    fn peekFrom(buf: []u8): !RecvFromResult;
    fn tryClone(): !UdpSocket;
    fn setNonblocking(nb: bool): !void;
    fn isNonblocking(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
    fn setBroadcast(enabled: bool): !void;
    fn broadcast(): !bool;
    fn setTtl(ttl_val: u32): !void;
    fn ttl(): !u32;
    fn setOnlyV6(only_v6: bool): !void;
    fn onlyV6(): !bool;
    fn setReadTimeout(dur: Duration?): !void;
    fn readTimeout(): !Duration?;
    fn setWriteTimeout(dur: Duration?): !void;
    fn writeTimeout(): !Duration?;
    fn setRecvBufferSize(size: usize): !void;
    fn recvBufferSize(): !usize;
    fn setSendBufferSize(size: usize): !void;
    fn sendBufferSize(): !usize;
    fn setMulticastLoopV4(loop: bool): !void;
    fn multicastLoopV4(): !bool;
    fn setMulticastTtlV4(ttl_val: u32): !void;
    fn multicastTtlV4(): !u32;
    fn setMulticastIfV4(iface: [4]u8): !void;
    fn multicastIfV4(): ![4]u8;
    fn joinMulticastV4(multiaddr: [4]u8, iface: [4]u8): !void;
    fn leaveMulticastV4(multiaddr: [4]u8, iface: [4]u8): !void;
    fn setMulticastLoopV6(loop: bool): !void;
    fn multicastLoopV6(): !bool;
    fn setMulticastHopsV6(hops: u32): !void;
    fn multicastHopsV6(): !u32;
    fn setMulticastIfV6(iface_idx: u32): !void;
    fn multicastIfV6(): !u32;
    fn joinMulticastV6(multiaddr: [16]u8, iface_idx: u32): !void;
    fn leaveMulticastV6(multiaddr: [16]u8, iface_idx: u32): !void;
}

export class UdpBuilder {
    sock: RawSocket,
    consumed: bool,
    fn newV4(): !UdpBuilder;
    fn newV6(): !UdpBuilder;
    fn asRawFd(): i32;
    fn bind(_: auto, addr: SocketAddr): !UdpSocket;
    fn ttl(_: auto, ttl_val: u32): !&mut UdpBuilder;
    fn onlyV6(_: auto, only_v6: bool): !&mut UdpBuilder;
    fn reuseAddress(_: auto, reuse: bool): !&mut UdpBuilder;
    fn getReuseAddress(): !bool;
    fn reusePort(_: auto, reuse: bool): !&mut UdpBuilder;
    fn getReusePort(): !bool;
    fn takeError(): !i32?;
    fn close(_: auto);
}

export class UnixTcpBuilderExt {
    fn reusePort(b: &mut TcpBuilder, reuse: bool): !&mut TcpBuilder;
    fn getReusePort(b: TcpBuilder): !bool;
    fn setRecvBufferSize(b: &mut TcpBuilder, size: usize): !&mut TcpBuilder;
    fn setSendBufferSize(b: &mut TcpBuilder, size: usize): !&mut TcpBuilder;
    fn setMark(b: &mut TcpBuilder, mark: u32): !&mut TcpBuilder;
    fn getMark(b: TcpBuilder): !u32;
}

export class UnixUdpBuilderExt {
    fn reusePort(b: &mut UdpBuilder, reuse: bool): !&mut UdpBuilder;
    fn getReusePort(b: UdpBuilder): !bool;
    fn setRecvBufferSize(b: &mut UdpBuilder, size: usize): !&mut UdpBuilder;
    fn setSendBufferSize(b: &mut UdpBuilder, size: usize): !&mut UdpBuilder;
}

export class UnixTcpStreamExt {
    fn setKeepaliveIdle(s: TcpStream, secs: u32): !void;
    fn keepaliveIdle(s: TcpStream): !u32;
    fn setKeepaliveInterval(s: TcpStream, secs: u32): !void;
    fn keepaliveInterval(s: TcpStream): !u32;
    fn setKeepaliveRetries(s: TcpStream, count: u32): !void;
    fn keepaliveRetries(s: TcpStream): !u32;
    fn setQuickack(s: TcpStream, enabled: bool): !void;
    fn quickack(s: TcpStream): !bool;
}

export class TcpStreamExt {
    fn setNodelay(s: TcpStream, enabled: bool): !void;
    fn nodelay(s: TcpStream): !bool;
    fn setKeepalive(s: TcpStream, dur: Duration?): !void;
    fn keepalive(s: TcpStream): !Duration?;
    fn setKeepaliveMs(s: TcpStream, ms: u32?): !void;
    fn keepaliveMs(s: TcpStream): !u32?;
    fn setLinger(s: TcpStream, dur: Duration?): !void;
    fn linger(s: TcpStream): !Duration?;
    fn setTtl(s: TcpStream, ttl_val: u32): !void;
    fn ttl(s: TcpStream): !u32;
    fn setReadTimeout(s: TcpStream, dur: Duration?): !void;
    fn readTimeout(s: TcpStream): !Duration?;
    fn setWriteTimeout(s: TcpStream, dur: Duration?): !void;
    fn writeTimeout(s: TcpStream): !Duration?;
    fn setRecvBufferSize(s: TcpStream, size: usize): !void;
    fn recvBufferSize(s: TcpStream): !usize;
    fn setSendBufferSize(s: TcpStream, size: usize): !void;
    fn sendBufferSize(s: TcpStream): !usize;
    fn setNonblocking(s: TcpStream, nb: bool): !void;
    fn takeError(s: TcpStream): !i32?;
    fn peek(s: TcpStream, buf: []u8): !usize;
}

export class TcpListenerExt {
    fn setTtl(l: TcpListener, ttl_val: u32): !void;
    fn ttl(l: TcpListener): !u32;
    fn setOnlyV6(l: TcpListener, only_v6: bool): !void;
    fn onlyV6(l: TcpListener): !bool;
    fn setNonblocking(l: TcpListener, nb: bool): !void;
    fn takeError(l: TcpListener): !i32?;
}

export class UdpSocketExt {
    fn setBroadcast(u: UdpSocket, b: bool): !void;
    fn broadcast(u: UdpSocket): !bool;
    fn setTtl(u: UdpSocket, ttl_val: u32): !void;
    fn ttl(u: UdpSocket): !u32;
    fn setOnlyV6(u: UdpSocket, only_v6: bool): !void;
    fn onlyV6(u: UdpSocket): !bool;
    fn setReadTimeout(u: UdpSocket, dur: Duration?): !void;
    fn readTimeout(u: UdpSocket): !Duration?;
    fn setWriteTimeout(u: UdpSocket, dur: Duration?): !void;
    fn writeTimeout(u: UdpSocket): !Duration?;
    fn setRecvBufferSize(u: UdpSocket, size: usize): !void;
    fn recvBufferSize(u: UdpSocket): !usize;
    fn setSendBufferSize(u: UdpSocket, size: usize): !void;
    fn sendBufferSize(u: UdpSocket): !usize;
    fn setMulticastLoopV4(u: UdpSocket, loop: bool): !void;
    fn multicastLoopV4(u: UdpSocket): !bool;
    fn setMulticastTtlV4(u: UdpSocket, ttl_val: u32): !void;
    fn multicastTtlV4(u: UdpSocket): !u32;
    fn setMulticastLoopV6(u: UdpSocket, loop: bool): !void;
    fn multicastLoopV6(u: UdpSocket): !bool;
    fn setMulticastHopsV6(u: UdpSocket, hops: u32): !void;
    fn multicastHopsV6(u: UdpSocket): !u32;
    fn setNonblocking(u: UdpSocket, nb: bool): !void;
    fn takeError(u: UdpSocket): !i32?;
}

export enum PlatformKind {
    Unix,
    Windows,
    Wasi
}

export class PollReadiness {
    readable: bool,
    writable: bool,
    err_flag: bool,
    hangup: bool,
    timed_out: bool,
    fn isReady(): bool;
}

export fn pollSocketReady(fd: i32, events: i16, timeout_ms: i32): !PollReadiness;
export fn pollManySockets(alloc: std.mem.Allocator, fds: &[]i32, events: i16, timeout_ms: i32): ![]PollReadiness;
export class SocketPair {
    left: RawSocket,
    right: RawSocket,
    fn createStream(): !SocketPair;
    fn createDgram(): !SocketPair;
    fn close(_: auto);
}

export class SocketOptionSnapshot {
    fd: i32,
    reuse_addr: bool,
    reuse_port: bool,
    broadcast: bool,
    keepalive: bool,
    nodelay: bool?,
    nonblocking: bool,
    ttl: u32?,
    recv_buf_size: usize,
    send_buf_size: usize,
    linger: Duration?,
    read_timeout: Duration?,
    write_timeout: Duration?,
    pending_error: i32,
    fn inspect(fd: i32): !SocketOptionSnapshot;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TcpKeepaliveConfig {
    idle_secs: u32,
    interval_secs: u32?,
    retries: u32?,
    fn withIdle(idle_secs: u32): TcpKeepaliveConfig;
    fn withInterval(interval_secs: u32): TcpKeepaliveConfig;
    fn withRetries(retries: u32): TcpKeepaliveConfig;
    fn applyTo(stream: TcpStream): !void;
}

export class SocketProfile {
    nodelay: bool?,
    reuse_addr: bool,
    reuse_port: bool,
    recv_buf_size: usize?,
    send_buf_size: usize?,
    read_timeout: Duration?,
    write_timeout: Duration?,
    ttl: u32?,
    linger: Duration?,
    nonblocking: bool,
    fn defaultProfile(): SocketProfile;
    fn lowLatency(): SocketProfile;
    fn highThroughput(): SocketProfile;
    fn applyToTcpStream(stream: TcpStream): !void;
    fn applyToTcpBuilder(builder: &mut TcpBuilder): !void;
    fn applyToUdpSocket(sock: UdpSocket): !void;
    fn applyToUdpBuilder(builder: &mut UdpBuilder): !void;
}

export fn resolveSocketAddrs(alloc: std.mem.Allocator, spec: &[]u8): ![]SocketAddr;
export fn connectFirstAvailable(addrs: &[]SocketAddr): !TcpStream;
export fn bindReusableTcpListener(addr: SocketAddr, backlog: i32): !TcpListener;
export fn bindReusableUdpSocket(addr: SocketAddr): !UdpSocket;
