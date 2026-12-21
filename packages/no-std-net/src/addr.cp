// packages/no-std-net/src/addr.cp
// SocketAddr, SocketAddrV4, SocketAddrV6, and ToSocketAddrs matching no_std_net::addr

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { IpAddr } from "./ip.cp";
const std = @import("std");

/// An IPv4 socket address (`ip:port`).
///
/// IPv4 socket addresses consist of an `Ipv4Addr` IP address and a 16-bit port number,
/// as stated in IETF RFC 793.
pub struct SocketAddrV4 {
    ip_val: Ipv4Addr,
    port_val: u16,

    /// Creates a new socket address from an IPv4 address and a port number.
    static fn init(ip_addr: Ipv4Addr, port_num: u16): SocketAddrV4 {
        return SocketAddrV4 { ip_val: ip_addr, port_val: port_num };
    }

    /// Returns the IP address associated with this socket address.
    fn ip(): Ipv4Addr {
        return _.ip_val;
    }

    /// Changes the IP address associated with this socket address.
    fn setIp(*_, new_ip: Ipv4Addr) {
        _.ip_val = new_ip;
    }

    /// Returns the port number associated with this socket address.
    fn port(): u16 {
        return _.port_val;
    }

    /// Changes the port number associated with this socket address.
    fn setPort(*_, new_port: u16) {
        _.port_val = new_port;
    }

    /// Total ordering: compares IP address first, then port.
    fn cmp(other: SocketAddrV4): i32 {
        const c = _.ip_val.cmp(other.ip_val);
        if (c != 0) return c;
        if (_.port_val < other.port_val) return -1;
        if (_.port_val > other.port_val) return 1;
        return 0;
    }

    fn eql(other: SocketAddrV4): bool {
        return _.ip_val.eql(other.ip_val) && _.port_val == other.port_val;
    }

    fn hash(): u64 {
        return _.ip_val.hash() ^ (@as(u64, _.port_val) *% 0x9e3779b97f4a7c15);
    }

    /// Formats as `a.b.c.d:port`.
    fn format(buf: []u8): []const u8 {
        let ip_buf: [16]u8 = undefined;
        const ip_str = _.ip_val.format(&ip_buf);
        return std.fmt.bufPrint(buf, "{s}:{d}", .{ip_str, _.port_val}) catch "";
    }

    fn toString(alloc: std.mem.Allocator): ![]u8 {
        let tmp: [32]u8 = undefined;
        return unsafe { alloc.dupe(u8, _.format(&tmp)) };
    }
}

/// An IPv6 socket address (`[ip]:port` or `[ip%scope_id]:port`).
///
/// IPv6 socket addresses consist of an `Ipv6Addr` IP address, a 16-bit port number,
/// as well as fields containing the traffic class/flow label (`flowinfo`) and
/// interface scope (`scope_id`), as stated in IETF RFC 2553.
pub struct SocketAddrV6 {
    ip_val: Ipv6Addr,
    port_val: u16,
    flowinfo_val: u32,
    scope_id_val: u32,

    /// Creates a new socket address from an IPv6 address, port, flowinfo, and scope_id.
    static fn init(ip_addr: Ipv6Addr, port_num: u16, flow: u32, scope: u32): SocketAddrV6 {
        return SocketAddrV6 {
            ip_val: ip_addr,
            port_val: port_num,
            flowinfo_val: flow,
            scope_id_val: scope,
        };
    }

    /// Returns the IP address associated with this socket address.
    fn ip(): Ipv6Addr {
        return _.ip_val;
    }

    /// Changes the IP address associated with this socket address.
    fn setIp(*_, new_ip: Ipv6Addr) {
        _.ip_val = new_ip;
    }

    /// Returns the port number associated with this socket address.
    fn port(): u16 {
        return _.port_val;
    }

    /// Changes the port number associated with this socket address.
    fn setPort(*_, new_port: u16) {
        _.port_val = new_port;
    }

    /// Returns the flow information associated with this address.
    fn flowinfo(): u32 {
        return _.flowinfo_val;
    }

    /// Changes the flow information associated with this socket address.
    fn setFlowinfo(*_, new_flowinfo: u32) {
        _.flowinfo_val = new_flowinfo;
    }

    /// Returns the scope ID associated with this address.
    fn scopeId(): u32 {
        return _.scope_id_val;
    }

    /// Changes the scope ID associated with this socket address.
    fn setScopeId(*_, new_scope_id: u32) {
        _.scope_id_val = new_scope_id;
    }

    /// Total ordering: compares IP, port, flowinfo, then scope_id.
    fn cmp(other: SocketAddrV6): i32 {
        const c = _.ip_val.cmp(other.ip_val);
        if (c != 0) return c;
        if (_.port_val < other.port_val) return -1;
        if (_.port_val > other.port_val) return 1;
        if (_.flowinfo_val < other.flowinfo_val) return -1;
        if (_.flowinfo_val > other.flowinfo_val) return 1;
        if (_.scope_id_val < other.scope_id_val) return -1;
        if (_.scope_id_val > other.scope_id_val) return 1;
        return 0;
    }

    fn eql(other: SocketAddrV6): bool {
        return _.cmp(other) == 0;
    }

    fn hash(): u64 {
        let h = _.ip_val.hash();
        h ^= @as(u64, _.port_val) *% 0x9e3779b97f4a7c15;
        h ^= @as(u64, _.flowinfo_val) *% 0xbf58476d1ce4e5b9;
        h ^= @as(u64, _.scope_id_val) *% 0x94d049bb133111eb;
        return h;
    }

    /// Formats as `[ip]:port` when scope_id == 0, or `[ip%scope_id]:port` otherwise.
    fn format(buf: []u8): []const u8 {
        let ip_buf: [48]u8 = undefined;
        const ip_str = _.ip_val.format(&ip_buf);
        if (_.scope_id_val == 0) {
            return std.fmt.bufPrint(buf, "[{s}]:{d}", .{ip_str, _.port_val}) catch "";
        }
        return std.fmt.bufPrint(buf, "[{s}%{d}]:{d}", .{ip_str, _.scope_id_val, _.port_val}) catch "";
    }

    fn toString(alloc: std.mem.Allocator): ![]u8 {
        let tmp: [72]u8 = undefined;
        return unsafe { alloc.dupe(u8, _.format(&tmp)) };
    }
}

/// An internet socket address, either IPv4 or IPv6.
pub enum SocketAddr {
    /// An IPv4 socket address.
    V4: SocketAddrV4,
    /// An IPv6 socket address.
    V6: SocketAddrV6,

    /// Creates a new socket address from an `IpAddr` and a port number.
    static fn init(ip_addr: IpAddr, port_num: u16): SocketAddr {
        return switch (ip_addr) {
            IpAddr.V4 => |v4| SocketAddr { V4: SocketAddrV4.init(v4, port_num) },
            IpAddr.V6 => |v6| SocketAddr { V6: SocketAddrV6.init(v6, port_num, 0, 0) },
        };
    }

    static fn fromV4(a: u8, b: u8, c: u8, d: u8, port_num: u16): SocketAddr {
        return SocketAddr { V4: SocketAddrV4.init(Ipv4Addr.init(a, b, c, d), port_num) };
    }

    static fn fromV6(segs: [8]u16, port_num: u16, flow: u32, scope: u32): SocketAddr {
        return SocketAddr { V6: SocketAddrV6.init(Ipv6Addr.fromSegments(segs), port_num, flow, scope) };
    }

    /// Returns the IP address associated with this socket address.
    fn ip(): IpAddr {
        return switch (_) {
            SocketAddr.V4 => |v4| IpAddr { V4: v4.ip() },
            SocketAddr.V6 => |v6| IpAddr { V6: v6.ip() },
        };
    }

    /// Changes the IP address associated with this socket address.
    fn setIp(*_, new_ip: IpAddr) {
        const p = _.port();
        switch (new_ip) {
            IpAddr.V4 => |v4| {
                _.* = SocketAddr { V4: SocketAddrV4.init(v4, p) };
            },
            IpAddr.V6 => |v6| {
                switch (_.*) {
                    SocketAddr.V6 => |*cur6| { cur6.setIp(v6); },
                    SocketAddr.V4 => {
                        _.* = SocketAddr { V6: SocketAddrV6.init(v6, p, 0, 0) };
                    },
                }
            },
        }
    }

    /// Returns the port number associated with this socket address.
    fn port(): u16 {
        return switch (_) {
            SocketAddr.V4 => |v4| v4.port(),
            SocketAddr.V6 => |v6| v6.port(),
        };
    }

    /// Changes the port number associated with this socket address.
    fn setPort(*_, new_port: u16) {
        switch (_.*) {
            SocketAddr.V4 => |*v4| { v4.setPort(new_port); },
            SocketAddr.V6 => |*v6| { v6.setPort(new_port); },
        }
    }

    /// Returns `true` if the IP address in this `SocketAddr` is an IPv4 address.
    fn isIpv4(): bool {
        return switch (_) {
            SocketAddr.V4 => true,
            SocketAddr.V6 => false,
        };
    }

    /// Returns `true` if the IP address in this `SocketAddr` is an IPv6 address.
    fn isIpv6(): bool {
        return switch (_) {
            SocketAddr.V4 => false,
            SocketAddr.V6 => true,
        };
    }

    /// Total ordering: V4 socket addresses sort before V6 socket addresses.
    fn cmp(other: SocketAddr): i32 {
        return switch (_) {
            SocketAddr.V4 => |a| switch (other) {
                SocketAddr.V4 => |b| a.cmp(b),
                SocketAddr.V6 => -1,
            },
            SocketAddr.V6 => |a| switch (other) {
                SocketAddr.V4 => 1,
                SocketAddr.V6 => |b| a.cmp(b),
            },
        };
    }

    fn eql(other: SocketAddr): bool {
        return _.cmp(other) == 0;
    }

    fn hash(): u64 {
        return switch (_) {
            SocketAddr.V4 => |v4| v4.hash() ^ 0x44444444,
            SocketAddr.V6 => |v6| v6.hash() ^ 0x66666666,
        };
    }

    fn format(buf: []u8): []const u8 {
        return switch (_) {
            SocketAddr.V4 => |v4| v4.format(buf),
            SocketAddr.V6 => |v6| v6.format(buf),
        };
    }

    fn toString(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            SocketAddr.V4 => |v4| v4.toString(alloc),
            SocketAddr.V6 => |v6| v6.toString(alloc),
        };
    }
}

/// Iterator over one or more resolved SocketAddrs (mirrors `ToSocketAddrs::Iter`).
pub struct SocketAddrIter {
    items: []const SocketAddr,
    idx: usize,

    static fn fromSlice(slice: []const SocketAddr): SocketAddrIter {
        return SocketAddrIter { items: slice, idx: 0 };
    }

    fn next(*_): SocketAddr? {
        if (_.idx >= _.items.len) return null;
        const v = _.items[_.idx];
        _.idx += 1;
        return v;
    }

    fn remaining(): usize {
        if (_.idx >= _.items.len) return 0;
        return _.items.len - _.idx;
    }
}
