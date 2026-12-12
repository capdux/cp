// Capability-based Network Pool (mirrors cap-std/src/net/pool.rs).
const std = @import("std");
import {
    AmbientAuthority,
    CapIoError,
    IpNet,
    Ipv4Addr,
    Ipv4Net,
    Pool,
    SocketAddr,
    parseSocketAddrV4,
} from "cap-primitives";
import { TcpListener, TcpStream } from "./net_tcp.cp";
import { UdpSocket } from "./net_udp.cp";

/// Capability-based network authority pool (`cap_std::net::Pool`) that gates every
/// TCP/UDP bind, connect, and sendTo operation against explicit IP/CIDR/port grants.
pub struct CapPool {
    inner: Pool;

    pub static fn init(allocator: std.mem.Allocator): CapPool {
        return .{ .inner = Pool.init(allocator) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn clone(allocator: std.mem.Allocator): CapPool! {
        return .{ .inner = try _.inner.clone(allocator) };
    }

    pub fn grantCount(): usize {
        return _.inner.grantCount();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn insertSocketAddr(*_, addr: SocketAddr, auth: AmbientAuthority): void! {
        try _.inner.insertSocketAddr(addr, auth);
    }

    pub fn insertSocketV4(*_, text: []const u8, auth: AmbientAuthority): void! {
        const addr = try parseSocketAddrV4(text);
        try _.inner.insertSocketAddr(addr, auth);
    }

    pub fn insertIpNet(*_, net: IpNet, port: u16, auth: AmbientAuthority): void! {
        try _.inner.insertIpNet(net, port, auth);
    }

    pub fn insertIpNetPortAny(*_, net: IpNet, auth: AmbientAuthority): void! {
        try _.inner.insertIpNetPortAny(net, auth);
    }

    pub fn insertIpNetPortRange(*_, net: IpNet, start_port: u16, end_port: u16?, auth: AmbientAuthority): void! {
        try _.inner.insertIpNetPortRange(net, start_port, end_port, auth);
    }

    pub fn allows(addr: SocketAddr): bool {
        return _.inner.allows(addr);
    }

    pub fn checkAddr(addr: SocketAddr): void! {
        return _.inner.checkAddr(addr);
    }

    /// Bind a `TcpListener` on `addr` only if authorized by this `CapPool`.
    pub fn bindTcpListener(addr: SocketAddr): TcpListener! {
        try _.inner.checkAddr(addr);
        return TcpListener.bindAuthorized(addr, 128);
    }

    /// Connect a `TcpStream` to `addr` only if authorized by this `CapPool`.
    pub fn connectTcpStream(addr: SocketAddr): TcpStream! {
        try _.inner.checkAddr(addr);
        return TcpStream.connectAuthorized(addr);
    }

    /// Bind a `UdpSocket` on `addr` only if authorized by this `CapPool`.
    pub fn bindUdpSocket(addr: SocketAddr): UdpSocket! {
        try _.inner.checkAddr(addr);
        return UdpSocket.bindAuthorized(addr);
    }

    /// Connect a `UdpSocket` to `addr` only if authorized by this `CapPool`.
    pub fn connectUdpSocket(addr: SocketAddr): UdpSocket! {
        try _.inner.checkAddr(addr);
        return UdpSocket.connectAuthorized(addr);
    }

    /// Send a UDP datagram via `sock` to `dest` only if `dest` is authorized by this `CapPool`.
    pub fn sendToUdpSocket(sock: *UdpSocket, data: []const u8, dest: SocketAddr): usize! {
        try _.inner.checkAddr(dest);
        return sock.sendToAuthorized(data, dest);
    }
}
