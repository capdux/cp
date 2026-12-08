// Polymorphic `AsyncToSocketAddrs` (AddrSpec), split halves (TcpReadHalf/TcpWriteHalf,
// UnixReadHalf/UnixWriteHalf), IPv6 multicast options, and socket buffer/keepalive tuning.
// Ported from crates.io/async-net@2.0.0 src/addr.rs, src/tcp.rs, src/udp.rs, src/unix.rs.

import {
    SocketAddr,
    SocketAddrV4,
    SocketAddrV6,
    Shutdown,
    ResolvedAddrs,
    resolve,
    resolveHostPort,
    setSockOptInt,
    getSockOptInt,
    SOL_SOCKET_VAL,
} from "./addr.cp";
import { TcpStream } from "./tcp.cp";
import { UdpSocket } from "./udp.cp";
import { UnixStream, UnixDatagram } from "./unix.cp";

const std = @import("std");
const c = std.c;

pub const SO_KEEPALIVE_VAL: u32 = 9;
pub const SO_SNDBUF_VAL: u32 = 7;
pub const SO_RCVBUF_VAL: u32 = 8;
pub const SO_REUSEPORT_VAL: u32 = 15;
pub const IPPROTO_IPV6_VAL: c_int = 41;
pub const IPV6_V6ONLY_VAL: u32 = 26;
pub const IPV6_MULTICAST_HOPS_VAL: u32 = 18;
pub const IPV6_MULTICAST_LOOP_VAL: u32 = 19;
pub const IPV6_ADD_MEMBERSHIP_VAL: u32 = 20;
pub const IPV6_DROP_MEMBERSHIP_VAL: u32 = 21;

/// IPv6 multicast group request (`struct ipv6_mreq`).
@[repr(C)]
pub struct Ipv6Mreq {
    pub ipv6mr_multiaddr: [16]u8,
    pub ipv6mr_interface: u32,
}

/// Discriminant for `AddrSpec` matching `async_net::AsyncToSocketAddrs` input variants.
pub enum AddrSpecKind {
    SocketAddr,
    Str,
    HostPort,
    Slice,
}

/// Polymorphic address specification accepted by `resolveSpec` / `bindSpec` / `connectSpec`.
pub struct AddrSpec {
    pub kind: AddrSpecKind,
    pub addr: SocketAddr,
    pub str_val: []const u8,
    pub host_val: []const u8,
    pub port_val: u16,
    pub slice_val: []const SocketAddr,

    pub static fn fromAddr(addr: SocketAddr): AddrSpec {
        return AddrSpec {
            kind: AddrSpecKind.SocketAddr,
            addr: addr,
            str_val: "",
            host_val: "",
            port_val: 0,
            slice_val: &.{},
        };
    }

    pub static fn fromV4(v4: SocketAddrV4): AddrSpec {
        return AddrSpec.fromAddr(SocketAddr.fromV4(v4));
    }

    pub static fn fromV6(v6: SocketAddrV6): AddrSpec {
        return AddrSpec.fromAddr(SocketAddr.fromV6(v6));
    }

    pub static fn fromStr(s: []const u8): AddrSpec {
        return AddrSpec {
            kind: AddrSpecKind.Str,
            addr: SocketAddr.loopbackV4(0),
            str_val: s,
            host_val: "",
            port_val: 0,
            slice_val: &.{},
        };
    }

    pub static fn fromHostPort(host: []const u8, port: u16): AddrSpec {
        return AddrSpec {
            kind: AddrSpecKind.HostPort,
            addr: SocketAddr.loopbackV4(port),
            str_val: "",
            host_val: host,
            port_val: port,
            slice_val: &.{},
        };
    }

    pub static fn fromSlice(addrs: []const SocketAddr): AddrSpec {
        return AddrSpec {
            kind: AddrSpecKind.Slice,
            addr: SocketAddr.loopbackV4(0),
            str_val: "",
            host_val: "",
            port_val: 0,
            slice_val: addrs,
        };
    }

    /// Resolve this `AddrSpec` into an owned `ResolvedAddrs` list.
    pub fn toSocketAddrs(allocator: std.mem.Allocator): !ResolvedAddrs {
        switch (_.kind) {
            AddrSpecKind.SocketAddr => {
                let arr = try allocator.alloc(SocketAddr, 1);
                arr[0] = _.addr;
                return ResolvedAddrs { allocator: allocator, items: arr };
            },
            AddrSpecKind.Str => {
                return try resolve(allocator, _.str_val);
            },
            AddrSpecKind.HostPort => {
                return try resolveHostPort(allocator, _.host_val, _.port_val);
            },
            AddrSpecKind.Slice => {
                let arr = try allocator.dupe(SocketAddr, _.slice_val);
                return ResolvedAddrs { allocator: allocator, items: arr };
            },
        }
    }
}

/// Read half of a split `TcpStream`.
pub struct TcpReadHalf {
    pub stream: *TcpStream,

    pub fn read(*_, buf: []u8): !usize {
        return try _.stream.read(buf);
    }

    pub fn readExact(*_, buf: []u8): !void {
        try _.stream.readExact(buf);
    }

    pub fn peek(*_, buf: []u8): !usize {
        return try _.stream.peek(buf);
    }

    pub fn pollReadable(timeout_ms: i32): !bool {
        return try _.stream.pollReadable(timeout_ms);
    }

    pub fn shutdown(): !void {
        try _.stream.shutdown(Shutdown.Read);
    }
}

/// Write half of a split `TcpStream`.
pub struct TcpWriteHalf {
    pub stream: *TcpStream,

    pub fn write(*_, data: []const u8): !usize {
        return try _.stream.write(data);
    }

    pub fn writeAll(*_, data: []const u8): !void {
        try _.stream.writeAll(data);
    }

    pub fn pollWritable(timeout_ms: i32): !bool {
        return try _.stream.pollWritable(timeout_ms);
    }

    pub fn shutdown(): !void {
        try _.stream.shutdown(Shutdown.Write);
    }
}

/// Borrowed split pair `(read_half, write_half)` for a `TcpStream`.
pub struct TcpSplitHalves {
    pub reader: TcpReadHalf,
    pub writer: TcpWriteHalf,
}

pub fn splitTcpStream(stream: *TcpStream): TcpSplitHalves {
    return TcpSplitHalves {
        reader: TcpReadHalf { stream: stream },
        writer: TcpWriteHalf { stream: stream },
    };
}

/// Read all bytes from a `TcpStream` until EOF, up to `max_bytes`.
pub fn tcpReadToEnd(allocator: std.mem.Allocator, stream: *TcpStream, max_bytes: usize): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let chunk: [4096]u8 = undefined;
    while (out.items.len < max_bytes) {
        const avail = @min(chunk.len, max_bytes - out.items.len);
        const n = try stream.read(chunk[0..avail]);
        if (n == 0) break;
        try out.appendSlice(allocator, chunk[0..n]);
    }
    return try out.toOwnedSlice(allocator);
}

/// Read a single `\n`-delimited line from a `TcpStream` (strips optional trailing `\r\n`).
pub fn tcpReadLine(allocator: std.mem.Allocator, stream: *TcpStream, max_len: usize): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let b: [1]u8 = [0];
    while (out.items.len < max_len) {
        const n = try stream.read(b[0..]);
        if (n == 0) break;
        if (b[0] == '\n') break;
        try out.append(allocator, b[0]);
    }
    if (out.items.len > 0 and out.items[out.items.len - 1] == '\r') {
        * = out.pop();
    }
    return try out.toOwnedSlice(allocator);
}

/// Read half of a split `UnixStream`.
pub struct UnixReadHalf {
    pub stream: *UnixStream,

    pub fn read(*_, buf: []u8): !usize { return try _.stream.read(buf); }
    pub fn readExact(*_, buf: []u8): !void { try _.stream.readExact(buf); }
    pub fn peek(*_, buf: []u8): !usize { return try _.stream.peek(buf); }
    pub fn shutdown(): !void { try _.stream.shutdown(Shutdown.Read); }
}

/// Write half of a split `UnixStream`.
pub struct UnixWriteHalf {
    pub stream: *UnixStream,

    pub fn write(*_, data: []const u8): !usize { return try _.stream.write(data); }
    pub fn writeAll(*_, data: []const u8): !void { try _.stream.writeAll(data); }
    pub fn shutdown(): !void { try _.stream.shutdown(Shutdown.Write); }
}

/// Borrowed split pair for `UnixStream`.
pub struct UnixSplitHalves {
    pub reader: UnixReadHalf,
    pub writer: UnixWriteHalf,
}

pub fn splitUnixStream(stream: *UnixStream): UnixSplitHalves {
    return UnixSplitHalves {
        reader: UnixReadHalf { stream: stream },
        writer: UnixWriteHalf { stream: stream },
    };
}

/// Socket option helpers (keepalive, send/recv buffer sizes, reuseport, IPv6 multicast).
pub fn setKeepalive(fd: i32, on: bool): !void {
    try setSockOptInt(fd, SOL_SOCKET_VAL, SO_KEEPALIVE_VAL, if (on) 1 else 0);
}

pub fn getKeepalive(fd: i32): !bool {
    return (try getSockOptInt(fd, SOL_SOCKET_VAL, SO_KEEPALIVE_VAL)) != 0;
}

pub fn setSendBufferSize(fd: i32, bytes: u32): !void {
    try setSockOptInt(fd, SOL_SOCKET_VAL, SO_SNDBUF_VAL, @intCast(bytes));
}

pub fn getSendBufferSize(fd: i32): !u32 {
    return @intCast(try getSockOptInt(fd, SOL_SOCKET_VAL, SO_SNDBUF_VAL));
}

pub fn setRecvBufferSize(fd: i32, bytes: u32): !void {
    try setSockOptInt(fd, SOL_SOCKET_VAL, SO_RCVBUF_VAL, @intCast(bytes));
}

pub fn getRecvBufferSize(fd: i32): !u32 {
    return @intCast(try getSockOptInt(fd, SOL_SOCKET_VAL, SO_RCVBUF_VAL));
}

pub fn setReusePort(fd: i32, on: bool): !void {
    try setSockOptInt(fd, SOL_SOCKET_VAL, SO_REUSEPORT_VAL, if (on) 1 else 0);
}

pub fn setIpv6Only(fd: i32, on: bool): !void {
    try setSockOptInt(fd, IPPROTO_IPV6_VAL, IPV6_V6ONLY_VAL, if (on) 1 else 0);
}

pub fn setMulticastLoopV6(sock: *const UdpSocket, on: bool): !void {
    try setSockOptInt(sock.fd, IPPROTO_IPV6_VAL, IPV6_MULTICAST_LOOP_VAL, if (on) 1 else 0);
}

pub fn getMulticastLoopV6(sock: *const UdpSocket): !bool {
    return (try getSockOptInt(sock.fd, IPPROTO_IPV6_VAL, IPV6_MULTICAST_LOOP_VAL)) != 0;
}

pub fn setMulticastHopsV6(sock: *const UdpSocket, hops: u32): !void {
    try setSockOptInt(sock.fd, IPPROTO_IPV6_VAL, IPV6_MULTICAST_HOPS_VAL, @intCast(hops));
}

pub fn joinMulticastV6(sock: *const UdpSocket, multiaddr: [16]u8, iface_index: u32): !void {
    const mreq = Ipv6Mreq { ipv6mr_multiaddr: multiaddr, ipv6mr_interface: iface_index };
    if (unsafe { c.setsockopt(sock.fd, IPPROTO_IPV6_VAL, IPV6_ADD_MEMBERSHIP_VAL, @ptrCast(&mreq), @sizeOf(Ipv6Mreq)) } != 0) {
        return error.JoinMulticastV6Failed;
    }
}

pub fn leaveMulticastV6(sock: *const UdpSocket, multiaddr: [16]u8, iface_index: u32): !void {
    const mreq = Ipv6Mreq { ipv6mr_multiaddr: multiaddr, ipv6mr_interface: iface_index };
    if (unsafe { c.setsockopt(sock.fd, IPPROTO_IPV6_VAL, IPV6_DROP_MEMBERSHIP_VAL, @ptrCast(&mreq), @sizeOf(Ipv6Mreq)) } != 0) {
        return error.LeaveMulticastV6Failed;
    }
}

/// Remove a Unix domain socket path from the filesystem if it exists (cleanup helper).
pub fn unlinkUnixPath(allocator: std.mem.Allocator, path: []const u8) {
    let z = allocator.allocSentinel(u8, path.len, 0) catch return;
    defer allocator.free(z);
    std.mem.copyForwards(u8, z[0..path.len], path);
    * = unsafe { c.unlink(z.ptr) };
}
