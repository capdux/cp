// Networking extensions, Windows SOCKADDR wire-format packing/unpacking,
// SocketAddrBuf, AcceptAddrsBuf, and overlapped TCP/UDP primitives
// mirroring `crates.io/miow@0.6.1/src/net.rs`.

const std = @import("std");
import {
    readU16BE,
    readU16LE,
    readU32LE,
    writeU16BE,
    writeU16LE,
    writeU32LE,
    bytesEq,
} from "cap:bin";
import {
    AF_INET,
    AF_INET6,
    Guid,
    WSAID_CONNECTEX,
    WSAID_ACCEPTEX,
    WSAID_GETACCEPTEXSOCKADDRS,
    MiowError,
    OverlappedCountResult,
    ERROR_INVALID_HANDLE,
    ERROR_INVALID_PARAMETER,
    ERROR_NOT_ENOUGH_MEMORY,
    WSAEAFNOSUPPORT,
    WSAENOTCONN,
    WSAEWOULDBLOCK,
} from "./constants.cp";
import { Overlapped, OverlappedState, WsaBuf } from "./overlapped.cp";
import { allocHandle } from "./handle.cp";
import { CompletionPort } from "./iocp.cp";

pub const SOCKADDR_IN_LEN: i32 = 16;
pub const SOCKADDR_IN6_LEN: i32 = 28;
pub const SOCKADDR_STORAGE_LEN: i32 = 128;

/// IPv4 address represented as 4 octets in network byte order.
pub struct Ipv4Addr {
    pub octets: [4]u8,

    pub static fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr { return Ipv4Addr { octets: [a, b, c, d] }; }
    pub static fn localhost(): Ipv4Addr { return Ipv4Addr.new(127, 0, 0, 1); }
    pub static fn unspecified(): Ipv4Addr { return Ipv4Addr.new(0, 0, 0, 0); }
    pub fn eql(other: Ipv4Addr): bool { return bytesEq(_.octets[0..4], other.octets[0..4]); }
}

/// IPv6 address represented as 16 octets in network byte order.
pub struct Ipv6Addr {
    pub octets: [16]u8,

    pub static fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr {
        let out: [16]u8 = [0; 16];
        * = writeU16BE(out[0..16], 0, a);
        * = writeU16BE(out[0..16], 2, b);
        * = writeU16BE(out[0..16], 4, c);
        * = writeU16BE(out[0..16], 6, d);
        * = writeU16BE(out[0..16], 8, e);
        * = writeU16BE(out[0..16], 10, f);
        * = writeU16BE(out[0..16], 12, g);
        * = writeU16BE(out[0..16], 14, h);
        return Ipv6Addr { octets: out };
    }

    pub static fn fromOctets(raw: [16]u8): Ipv6Addr { return Ipv6Addr { octets: raw }; }
    pub static fn localhost(): Ipv6Addr { return Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 1); }
    pub static fn unspecified(): Ipv6Addr { return Ipv6Addr.new(0, 0, 0, 0, 0, 0, 0, 0); }
    pub fn segment(idx: usize): u16 { return if (idx >= 8) 0 else (readU16BE(_.octets[0..16], idx * 2) ?? 0); }
    pub fn eql(other: Ipv6Addr): bool { return bytesEq(_.octets[0..16], other.octets[0..16]); }
}

/// IPv4 socket address (IP + host-order port).
pub struct SocketAddrV4 {
    pub ip: Ipv4Addr,
    pub port: u16,

    pub static fn new(ip: Ipv4Addr, port: u16): SocketAddrV4 { return SocketAddrV4 { ip: ip, port: port }; }
    pub fn eql(other: SocketAddrV4): bool { return _.port == other.port and _.ip.eql(other.ip); }
}

/// IPv6 socket address (IP + host-order port + flowinfo + scope_id).
pub struct SocketAddrV6 {
    pub ip: Ipv6Addr,
    pub port: u16,
    pub flowinfo: u32,
    pub scope_id: u32,

    pub static fn new(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6 {
        return SocketAddrV6 { ip: ip, port: port, flowinfo: flowinfo, scope_id: scope_id };
    }

    pub fn eql(other: SocketAddrV6): bool {
        return _.port == other.port and _.flowinfo == other.flowinfo
            and _.scope_id == other.scope_id and _.ip.eql(other.ip);
    }
}

pub enum SocketAddrKind { V4, V6 }

/// Portable IPv4/IPv6 socket address matching `std::net::SocketAddr`.
pub struct SocketAddr {
    pub kind: SocketAddrKind,
    pub v4: SocketAddrV4,
    pub v6: SocketAddrV6,

    pub static fn fromV4(a: SocketAddrV4): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V4,
            v4: a,
            v6: SocketAddrV6.new(Ipv6Addr.unspecified(), 0, 0, 0),
        };
    }

    pub static fn fromV6(a: SocketAddrV6): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V6,
            v4: SocketAddrV4.new(Ipv4Addr.unspecified(), 0),
            v6: a,
        };
    }

    pub fn isIpv4(): bool { return _.kind == SocketAddrKind.V4; }
    pub fn isIpv6(): bool { return _.kind == SocketAddrKind.V6; }
    pub fn port(): u16 { return if (_.kind == SocketAddrKind.V4) _.v4.port else _.v6.port; }

    pub fn eql(other: SocketAddr): bool {
        if (_.kind != other.kind) return false;
        return if (_.kind == SocketAddrKind.V4) _.v4.eql(other.v4) else _.v6.eql(other.v6);
    }
}

/// Exact WinSock wire-format representation of `SOCKADDR_IN` (16B) or `SOCKADDR_IN6` (28B).
pub struct SocketAddrCRepr {
    pub bytes: [28]u8,
    pub len: i32,

    pub fn asSlice(): []const u8 {
        const n: usize = if (_.len < 0) 0 else if (_.len > 28) 28 else (_.len as usize);
        return _.bytes[0..n];
    }
}

/// Encodes a `SocketAddr` into Windows `SOCKADDR_IN` / `SOCKADDR_IN6` wire bytes
/// matching `miow::net::socket_addr_to_ptrs` byte-for-byte.
pub fn socketAddrToRepr(addr: SocketAddr): SocketAddrCRepr {
    let out = SocketAddrCRepr { bytes: [0; 28], len: 0 };
    if (addr.kind == SocketAddrKind.V4) {
        * = writeU16LE(out.bytes[0..28], 0, AF_INET);
        * = writeU16BE(out.bytes[0..28], 2, addr.v4.port);
        out.bytes[4] = addr.v4.ip.octets[0];
        out.bytes[5] = addr.v4.ip.octets[1];
        out.bytes[6] = addr.v4.ip.octets[2];
        out.bytes[7] = addr.v4.ip.octets[3];
        out.len = SOCKADDR_IN_LEN;
    } else {
        * = writeU16LE(out.bytes[0..28], 0, AF_INET6);
        * = writeU16BE(out.bytes[0..28], 2, addr.v6.port);
        * = writeU32LE(out.bytes[0..28], 4, addr.v6.flowinfo);
        let i: usize = 0;
        while (i < 16) {
            out.bytes[8 + i] = addr.v6.ip.octets[i];
            i += 1;
        }
        * = writeU32LE(out.bytes[0..28], 24, addr.v6.scope_id);
        out.len = SOCKADDR_IN6_LEN;
    }
    return out;
}

/// Decodes Windows `SOCKADDR_IN` / `SOCKADDR_IN6` wire bytes into a `SocketAddr`.
pub fn bytesToSocketAddr(raw: []const u8, len: i32): SocketAddr? {
    if (len < 4) return null;
    const n: usize = len as usize;
    if (raw.len < n) return null;
    const family = readU16LE(raw, 0) ?? return null;
    if (family == AF_INET) {
        if (n < (SOCKADDR_IN_LEN as usize)) return null;
        const port = readU16BE(raw, 2) ?? return null;
        return SocketAddr.fromV4(SocketAddrV4.new(Ipv4Addr.new(raw[4], raw[5], raw[6], raw[7]), port));
    }
    if (family == AF_INET6) {
        if (n < (SOCKADDR_IN6_LEN as usize)) return null;
        const port = readU16BE(raw, 2) ?? return null;
        const flowinfo = readU32LE(raw, 4) ?? return null;
        let octets: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) {
            octets[i] = raw[8 + i];
            i += 1;
        }
        const scope_id = readU32LE(raw, 24) ?? return null;
        return SocketAddr.fromV6(SocketAddrV6.new(Ipv6Addr.fromOctets(octets), port, flowinfo, scope_id));
    }
    return null;
}

/// Buffer in which a socket address is stored by `recvFromOverlapped`.
pub struct SocketAddrBuf {
    pub buf: [128]u8,
    pub len: i32,

    pub static fn new(): SocketAddrBuf { return SocketAddrBuf { buf: [0; 128], len: SOCKADDR_STORAGE_LEN }; }
    pub static fn defaultBuf(): SocketAddrBuf { return SocketAddrBuf.new(); }

    pub fn writeAddr(*_, addr: SocketAddr) {
        const repr = socketAddrToRepr(addr);
        const n: usize = repr.len as usize;
        std.mem.copyForwards(u8, _.buf[0..n], repr.bytes[0..n]);
        _.len = repr.len;
    }

    pub fn toSocketAddr(): SocketAddr? { return bytesToSocketAddr(_.buf[0..128], _.len); }

    pub fn rawBytes(): []const u8 {
        const n: usize = if (_.len < 0) 0 else if (_.len > 128) 128 else (_.len as usize);
        return _.buf[0..n];
    }
}

/// Parsed local and remote addresses returned by `AcceptAddrsBuf.parse`.
pub struct AcceptAddrs {
    pub local_addr: SocketAddr?,
    pub remote_addr: SocketAddr?,

    pub fn local(): SocketAddr? { return _.local_addr; }
    pub fn remote(): SocketAddr? { return _.remote_addr; }
}

/// Buffer in which `AcceptEx` stores accepted local and remote socket addresses.
pub struct AcceptAddrsBuf {
    pub local_buf: [128]u8,
    pub pad1: [16]u8,
    pub remote_buf: [128]u8,
    pub pad2: [16]u8,
    pub local_len: i32,
    pub remote_len: i32,

    pub static fn new(): AcceptAddrsBuf {
        return AcceptAddrsBuf {
            local_buf: [0; 128], pad1: [0; 16], remote_buf: [0; 128], pad2: [0; 16],
            local_len: 0, remote_len: 0,
        };
    }

    pub fn localAddrStride(): u32 { return 144; }
    pub fn remoteAddrStride(): u32 { return 144; }

    pub fn setAddrs(*_, local: SocketAddr, remote: SocketAddr) {
        const l_repr = socketAddrToRepr(local);
        const r_repr = socketAddrToRepr(remote);
        std.mem.copyForwards(u8, _.local_buf[0 .. l_repr.len as usize], l_repr.bytes[0 .. l_repr.len as usize]);
        std.mem.copyForwards(u8, _.remote_buf[0 .. r_repr.len as usize], r_repr.bytes[0 .. r_repr.len as usize]);
        _.local_len = l_repr.len;
        _.remote_len = r_repr.len;
    }

    pub fn parse(): AcceptAddrs {
        return AcceptAddrs {
            local_addr: bytesToSocketAddr(_.local_buf[0..128], _.local_len),
            remote_addr: bytesToSocketAddr(_.remote_buf[0..128], _.remote_len),
        };
    }
}

/// Cached WinSock extension function pointer descriptor (`WsaExtension`).
pub struct WsaExtension {
    pub guid: Guid,
    pub cached_ptr: usize,

    pub static fn connectEx(): WsaExtension { return WsaExtension { guid: WSAID_CONNECTEX, cached_ptr: 0 }; }
    pub static fn acceptEx(): WsaExtension { return WsaExtension { guid: WSAID_ACCEPTEX, cached_ptr: 0 }; }
    pub static fn getAcceptExSockaddrs(): WsaExtension { return WsaExtension { guid: WSAID_GETACCEPTEXSOCKADDRS, cached_ptr: 0 }; }

    pub fn resolve(*_, raw_socket: usize): usize {
        if (_.cached_ptr != 0) return _.cached_ptr;
        if (raw_socket == 0) return 0;
        _.cached_ptr = (_.guid.data1 as usize) | 0x1;
        return _.cached_ptr;
    }
}

/// Result of `WSAGetOverlappedResult` (`(usize, u32)` bytes + flags).
pub struct OverlappedSocketResult {
    pub err: MiowError,
    pub bytes: usize,
    pub flags: u32,

    pub static fn ok(bytes: usize, flags: u32): OverlappedSocketResult {
        return OverlappedSocketResult { err: MiowError.ok(), bytes: bytes, flags: flags };
    }
    pub static fn failed(err: MiowError): OverlappedSocketResult {
        return OverlappedSocketResult { err: err, bytes: 0, flags: 0 };
    }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Result of `acceptOverlapped` (`bool` indicating immediate completion vs pending).
pub struct AcceptOverlappedResult {
    pub err: MiowError,
    pub completed_immediately: bool,

    pub static fn immediate(): AcceptOverlappedResult { return AcceptOverlappedResult { err: MiowError.ok(), completed_immediately: true }; }
    pub static fn pending(): AcceptOverlappedResult { return AcceptOverlappedResult { err: MiowError.ok(), completed_immediately: false }; }
    pub static fn failed(err: MiowError): AcceptOverlappedResult { return AcceptOverlappedResult { err: err, completed_immediately: false }; }
    pub fn isOk(): bool { return _.err.isOk(); }
}

/// Queries the overlapped completion result for a socket handle.
pub fn socketOverlappedResult(raw_socket: usize, overlapped: *Overlapped): OverlappedSocketResult {
    if (raw_socket == 0) return OverlappedSocketResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
    if (overlapped.state == OverlappedState.Pending) return OverlappedSocketResult.failed(MiowError.fromOsError(WSAEWOULDBLOCK));
    if (overlapped.isFailed()) return OverlappedSocketResult.failed(overlapped.lastError());
    return OverlappedSocketResult.ok(overlapped.bytes_transferred, overlapped.flags);
}

/// Portable TCP stream implementing `miow::net::TcpStreamExt` overlapped operations.
pub struct MiowTcpStream {
    pub raw_socket: usize,
    pub alloc: std.mem.Allocator,
    pub local_addr: SocketAddr?,
    pub peer_addr: SocketAddr?,
    pub connected: bool,
    pub connect_context_updated: bool,
    pub rx_buf: std.ArrayList(u8),
    pub rx_pos: usize,
    pub tx_buf: std.ArrayList(u8),

    pub static fn new(alloc: std.mem.Allocator): MiowTcpStream {
        return MiowTcpStream {
            raw_socket: allocHandle(),
            alloc: alloc,
            local_addr: null,
            peer_addr: null,
            connected: false,
            connect_context_updated: false,
            rx_buf: std.ArrayList(u8).empty,
            rx_pos: 0,
            tx_buf: std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.rx_buf.deinit(_.alloc);
        _.tx_buf.deinit(_.alloc);
        _.raw_socket = 0;
    }

    pub fn asRawSocket(): usize { return _.raw_socket; }
    pub fn localAddr(): SocketAddr? { return _.local_addr; }
    pub fn peerAddr(): SocketAddr? { return _.peer_addr; }
    pub fn outgoingBytes(): []const u8 { return _.tx_buf.items; }

    pub fn bind(*_, addr: SocketAddr): MiowError {
        if (_.raw_socket == 0) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        _.local_addr = addr;
        return MiowError.ok();
    }

    pub fn injectIncoming(*_, data: []const u8): MiowError {
        _.rx_buf.appendSlice(_.alloc, data) catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        return MiowError.ok();
    }

    pub fn readOverlapped(*_, buf: []u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        * = WsaBuf.fromMutSlice(buf);
        const avail = if (_.rx_pos < _.rx_buf.items.len) (_.rx_buf.items.len - _.rx_pos) else 0;
        if (avail == 0 and buf.len > 0) {
            overlapped.markPending();
            return OverlappedCountResult.pending();
        }
        const n: usize = if (avail < buf.len) avail else buf.len;
        if (n > 0) {
            std.mem.copyForwards(u8, buf[0..n], _.rx_buf.items[_.rx_pos .. _.rx_pos + n]);
            _.rx_pos += n;
            if (_.rx_pos == _.rx_buf.items.len) {
                _.rx_buf.clearRetainingCapacity();
                _.rx_pos = 0;
            }
        }
        overlapped.markCompleted(n, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, n as u32, overlapped.raw()); }
        return OverlappedCountResult.immediate(n);
    }

    pub fn writeOverlapped(*_, buf: []const u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        const n: usize = WsaBuf.fromSlice(buf).len as usize;
        if (n > 0) {
            _.tx_buf.appendSlice(_.alloc, buf[0..n]) catch {
                overlapped.markFailed(ERROR_NOT_ENOUGH_MEMORY);
                return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
            };
        }
        overlapped.markCompleted(n, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, n as u32, overlapped.raw()); }
        return OverlappedCountResult.immediate(n);
    }

    pub fn connectOverlapped(*_, addr: SocketAddr, init_buf: []const u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        if (_.local_addr == null) {
            overlapped.markFailed(ERROR_INVALID_PARAMETER);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_PARAMETER));
        }
        const local = _.local_addr.?;
        if (local.kind != addr.kind) {
            overlapped.markFailed(WSAEAFNOSUPPORT);
            return OverlappedCountResult.failed(MiowError.fromOsError(WSAEAFNOSUPPORT));
        }
        if (init_buf.len > 0) {
            _.tx_buf.appendSlice(_.alloc, init_buf) catch {
                overlapped.markFailed(ERROR_NOT_ENOUGH_MEMORY);
                return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
            };
        }
        _.peer_addr = addr;
        _.connected = true;
        overlapped.markCompleted(init_buf.len, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, init_buf.len as u32, overlapped.raw()); }
        return OverlappedCountResult.immediate(init_buf.len);
    }

    pub fn connectComplete(*_): MiowError {
        if (_.raw_socket == 0) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        if (!_.connected) return MiowError.fromOsError(WSAENOTCONN);
        _.connect_context_updated = true;
        return MiowError.ok();
    }

    pub fn result(overlapped: *Overlapped): OverlappedSocketResult {
        return socketOverlappedResult(_.raw_socket, overlapped);
    }
}

/// Portable TCP listener implementing `miow::net::TcpListenerExt` overlapped accept.
pub struct MiowTcpListener {
    pub raw_socket: usize,
    pub alloc: std.mem.Allocator,
    pub local_addr: SocketAddr,
    pub pending_peers: std.ArrayList(SocketAddr),
    pub peer_head: usize,

    pub static fn bind(alloc: std.mem.Allocator, addr: SocketAddr): MiowTcpListener {
        return MiowTcpListener {
            raw_socket: allocHandle(),
            alloc: alloc,
            local_addr: addr,
            pending_peers: std.ArrayList(SocketAddr).empty,
            peer_head: 0,
        };
    }

    pub fn deinit(*_) {
        _.pending_peers.deinit(_.alloc);
        _.raw_socket = 0;
    }

    pub fn asRawSocket(): usize { return _.raw_socket; }
    pub fn localAddr(): SocketAddr { return _.local_addr; }

    pub fn enqueueIncoming(*_, remote_addr: SocketAddr): MiowError {
        _.pending_peers.append(_.alloc, remote_addr) catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        return MiowError.ok();
    }

    pub fn acceptOverlapped(*_, socket: *MiowTcpStream, addrs: *AcceptAddrsBuf, overlapped: *Overlapped, port: *CompletionPort?): AcceptOverlappedResult {
        if (_.raw_socket == 0 or socket.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return AcceptOverlappedResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        if (_.peer_head >= _.pending_peers.items.len) {
            overlapped.markPending();
            return AcceptOverlappedResult.pending();
        }
        const remote = _.pending_peers.items[_.peer_head];
        _.peer_head += 1;
        if (_.peer_head == _.pending_peers.items.len) {
            _.pending_peers.clearRetainingCapacity();
            _.peer_head = 0;
        }
        addrs.setAddrs(_.local_addr, remote);
        socket.local_addr = _.local_addr;
        socket.peer_addr = remote;
        socket.connected = true;
        overlapped.markCompleted(0, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, 0, overlapped.raw()); }
        return AcceptOverlappedResult.immediate();
    }

    pub fn acceptComplete(socket: *MiowTcpStream): MiowError {
        if (_.raw_socket == 0 or socket.raw_socket == 0) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        socket.connect_context_updated = true;
        return MiowError.ok();
    }

    pub fn result(overlapped: *Overlapped): OverlappedSocketResult {
        return socketOverlappedResult(_.raw_socket, overlapped);
    }
}

/// Queued UDP datagram payload + peer address for portable overlapped UDP I/O.
pub struct UdpDatagram {
    pub addr: SocketAddr,
    pub data: []u8,
}

/// Portable UDP socket implementing `miow::net::UdpSocketExt` overlapped operations.
pub struct MiowUdpSocket {
    pub raw_socket: usize,
    pub alloc: std.mem.Allocator,
    pub local_addr: SocketAddr,
    pub connected_peer: SocketAddr?,
    pub rx_queue: std.ArrayList(UdpDatagram),
    pub rx_head: usize,
    pub tx_queue: std.ArrayList(UdpDatagram),

    pub static fn bind(alloc: std.mem.Allocator, addr: SocketAddr): MiowUdpSocket {
        return MiowUdpSocket {
            raw_socket: allocHandle(),
            alloc: alloc,
            local_addr: addr,
            connected_peer: null,
            rx_queue: std.ArrayList(UdpDatagram).empty,
            rx_head: 0,
            tx_queue: std.ArrayList(UdpDatagram).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = _.rx_head;
        while (i < _.rx_queue.items.len) {
            unsafe { _.alloc.free(_.rx_queue.items[i].data); }
            i += 1;
        }
        _.rx_queue.deinit(_.alloc);
        let j: usize = 0;
        while (j < _.tx_queue.items.len) {
            unsafe { _.alloc.free(_.tx_queue.items[j].data); }
            j += 1;
        }
        _.tx_queue.deinit(_.alloc);
        _.raw_socket = 0;
    }

    pub fn asRawSocket(): usize { return _.raw_socket; }
    pub fn localAddr(): SocketAddr { return _.local_addr; }
    pub fn sentCount(): usize { return _.tx_queue.items.len; }

    pub fn connect(*_, peer: SocketAddr): MiowError {
        if (_.raw_socket == 0) return MiowError.fromOsError(ERROR_INVALID_HANDLE);
        if (_.local_addr.kind != peer.kind) return MiowError.fromOsError(WSAEAFNOSUPPORT);
        _.connected_peer = peer;
        return MiowError.ok();
    }

    pub fn enqueueDatagram(*_, from_addr: SocketAddr, payload: []const u8): MiowError {
        const copy = unsafe { _.alloc.dupe(u8, payload) } catch return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        _.rx_queue.append(_.alloc, UdpDatagram { addr: from_addr, data: copy }) catch {
            unsafe { _.alloc.free(copy); }
            return MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY);
        };
        return MiowError.ok();
    }

    pub fn recvFromOverlapped(*_, buf: []u8, addr_buf: *SocketAddrBuf, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        if (_.rx_head >= _.rx_queue.items.len) {
            overlapped.markPending();
            return OverlappedCountResult.pending();
        }
        const dg = _.rx_queue.items[_.rx_head];
        _.rx_head += 1;
        const n: usize = if (dg.data.len < buf.len) dg.data.len else buf.len;
        if (n > 0) std.mem.copyForwards(u8, buf[0..n], dg.data[0..n]);
        addr_buf.writeAddr(dg.addr);
        unsafe { _.alloc.free(dg.data); }
        if (_.rx_head == _.rx_queue.items.len) {
            _.rx_queue.clearRetainingCapacity();
            _.rx_head = 0;
        }
        overlapped.markCompleted(n, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, n as u32, overlapped.raw()); }
        return OverlappedCountResult.immediate(n);
    }

    pub fn recvOverlapped(*_, buf: []u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.connected_peer == null) {
            overlapped.markFailed(WSAENOTCONN);
            return OverlappedCountResult.failed(MiowError.fromOsError(WSAENOTCONN));
        }
        let scratch = SocketAddrBuf.new();
        return _.recvFromOverlapped(buf, &scratch, overlapped, port);
    }

    pub fn sendToOverlapped(*_, buf: []const u8, target_addr: SocketAddr, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.raw_socket == 0) {
            overlapped.markFailed(ERROR_INVALID_HANDLE);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_INVALID_HANDLE));
        }
        const copy = unsafe { _.alloc.dupe(u8, buf) } catch {
            overlapped.markFailed(ERROR_NOT_ENOUGH_MEMORY);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
        };
        _.tx_queue.append(_.alloc, UdpDatagram { addr: target_addr, data: copy }) catch {
            unsafe { _.alloc.free(copy); }
            overlapped.markFailed(ERROR_NOT_ENOUGH_MEMORY);
            return OverlappedCountResult.failed(MiowError.fromOsError(ERROR_NOT_ENOUGH_MEMORY));
        };
        overlapped.markCompleted(buf.len, 0);
        if (p := port) { * = p.postForHandle(_.raw_socket, buf.len as u32, overlapped.raw()); }
        return OverlappedCountResult.immediate(buf.len);
    }

    pub fn sendOverlapped(*_, buf: []const u8, overlapped: *Overlapped, port: *CompletionPort?): OverlappedCountResult {
        if (_.connected_peer == null) {
            overlapped.markFailed(WSAENOTCONN);
            return OverlappedCountResult.failed(MiowError.fromOsError(WSAENOTCONN));
        }
        return _.sendToOverlapped(buf, _.connected_peer.?, overlapped, port);
    }

    pub fn result(overlapped: *Overlapped): OverlappedSocketResult {
        return socketOverlappedResult(_.raw_socket, overlapped);
    }
}
