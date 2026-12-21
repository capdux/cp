// Capability network extensions: TcpBinder, TcpConnecter, UdpBinder, UdpConnecter,
// socket configuration, and length-prefixed FramedTcpChannel (mirrors cap-net-ext & cap-std/net).
const std = @import("std");
import {
    CapIoError,
    Duration,
    Ipv4Addr,
    SocketAddr,
} from "cap-primitives";
import { CapPool } from "./net_pool.cp";
import { TcpListener, TcpStream } from "./net_tcp.cp";
import { UdpSocket } from "./net_udp.cp";

/// Socket configuration applied when creating or tuning TCP/UDP sockets.
pub struct SocketConfig {
    nodelay: bool = false;
    nonblocking: bool = false;
    reuse_addr: bool = true;
    backlog: u31 = 128;
    ttl: u32 = 64;
    read_timeout: Duration? = null;
    write_timeout: Duration? = null;

    pub static fn defaultConfig(): SocketConfig {
        return .{};
    }

    pub static fn lowLatency(): SocketConfig {
        return .{
            .nodelay = true,
            .nonblocking = false,
            .reuse_addr = true,
            .backlog = 256,
            .ttl = 64,
        };
    }
}

/// Attenuated TCP listener binding capability scoped to a specific `SocketAddr`.
pub struct TcpBinder {
    addr: SocketAddr;
    backlog: u31 = 128;

    /// Construct a `TcpBinder` only if `pool` permits `addr`.
    pub static fn fromPool(pool: *const CapPool, addr: SocketAddr, backlog: u31): TcpBinder! {
        try pool.checkAddr(addr);
        return .{
            .addr = addr,
            .backlog = if (backlog == 0) 128 else backlog,
        };
    }

    pub fn targetAddr(): SocketAddr {
        return _.addr;
    }

    pub fn bind(): TcpListener! {
        return TcpListener.bindAuthorized(_.addr, _.backlog);
    }
}

/// Attenuated TCP outbound connection capability scoped to a specific `SocketAddr`.
pub struct TcpConnecter {
    addr: SocketAddr;
    nodelay: bool = false;

    pub static fn fromPool(pool: *const CapPool, addr: SocketAddr): TcpConnecter! {
        try pool.checkAddr(addr);
        return .{ .addr = addr, .nodelay = false };
    }

    pub fn setNodelay(*_, v: bool) {
        _.nodelay = v;
    }

    pub fn targetAddr(): SocketAddr {
        return _.addr;
    }

    pub fn connect(): TcpStream! {
        let stream = try TcpStream.connectAuthorized(_.addr);
        errdefer stream.close();
        if (_.nodelay) {
            try stream.setNodelay(true);
        }
        return stream;
    }
}

/// Attenuated UDP bind capability scoped to a specific `SocketAddr`.
pub struct UdpBinder {
    addr: SocketAddr;
    broadcast: bool = false;

    pub static fn fromPool(pool: *const CapPool, addr: SocketAddr): UdpBinder! {
        try pool.checkAddr(addr);
        return .{ .addr = addr, .broadcast = false };
    }

    pub fn setBroadcast(*_, v: bool) {
        _.broadcast = v;
    }

    pub fn bind(): UdpSocket! {
        let sock = try UdpSocket.bindAuthorized(_.addr);
        errdefer sock.close();
        if (_.broadcast) {
            try sock.setBroadcast(true);
        }
        return sock;
    }
}

/// Attenuated UDP connect capability scoped to a specific `SocketAddr`.
pub struct UdpConnecter {
    addr: SocketAddr;

    pub static fn fromPool(pool: *const CapPool, addr: SocketAddr): UdpConnecter! {
        try pool.checkAddr(addr);
        return .{ .addr = addr };
    }

    pub fn connect(): UdpSocket! {
        return UdpSocket.connectAuthorized(_.addr);
    }
}

/// Length-prefixed binary message framing over a capability `TcpStream` (4-byte big-endian length header).
pub struct FramedTcpChannel {
    stream: TcpStream;
    max_frame_size: usize = 16 * 1024 * 1024;
    frames_sent: u64 = 0;
    frames_received: u64 = 0;

    pub static fn init(stream: TcpStream, max_frame_size: usize): FramedTcpChannel {
        return .{
            .stream = stream,
            .max_frame_size = if (max_frame_size == 0) 16 * 1024 * 1024 else max_frame_size,
            .frames_sent = 0,
            .frames_received = 0,
        };
    }

    pub fn close(*_) {
        _.stream.close();
    }

    pub fn sendFrame(*_, payload: []const u8): void! {
        if (payload.len > _.max_frame_size) {
            return CapIoError.InvalidInput;
        }
        const len_u32: u32 = @intCast(payload.len);
        const hdr: [4]u8 = [
            @intCast((len_u32 >> 24) & 0xFF),
            @intCast((len_u32 >> 16) & 0xFF),
            @intCast((len_u32 >> 8) & 0xFF),
            @intCast(len_u32 & 0xFF),
        ];
        try _.stream.writeAll(&hdr);
        if (payload.len > 0) {
            try _.stream.writeAll(payload);
        }
        _.frames_sent += 1;
    }

    pub fn recvFrameAlloc(*_, allocator: std.mem.Allocator): ([]u8)! {
        let hdr: [4]u8 = [0, 0, 0, 0];
        try _.stream.readExact(&hdr);
        const len_u32: u32 = (@as(u32, hdr[0]) << 24) |
            (@as(u32, hdr[1]) << 16) |
            (@as(u32, hdr[2]) << 8) |
            @as(u32, hdr[3]);
        const frame_len: usize = @intCast(len_u32);
        if (frame_len > _.max_frame_size) {
            return CapIoError.InvalidData;
        }
        let body = try unsafe { allocator.alloc(u8, frame_len) };
        errdefer { unsafe { allocator.free(body); } }
        if (frame_len > 0) {
            try _.stream.readExact(body);
        }
        _.frames_received += 1;
        return body;
    }
}

/// IPv4 multicast membership descriptor.
pub struct MulticastV4Group {
    multiaddr: Ipv4Addr;
    iface_addr: Ipv4Addr;

    pub static fn init(multiaddr: Ipv4Addr, iface_addr: Ipv4Addr): MulticastV4Group! {
        if (!multiaddr.isMulticast()) {
            return CapIoError.InvalidInput;
        }
        return .{
            .multiaddr = multiaddr,
            .iface_addr = iface_addr,
        };
    }

    pub fn isLocalInterface(): bool {
        return _.iface_addr.isLoopback() || _.iface_addr.isUnspecified();
    }
}
