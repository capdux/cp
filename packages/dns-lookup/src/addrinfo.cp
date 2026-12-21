// Thin wrapper around libc `getaddrinfo` / `freeaddrinfo` with `AddrInfoHints`, `AddrInfo`, `AddrInfoIter`.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/addrinfo.rs.

import {
    AddressFamily,
    Ipv4Addr,
    Ipv6Addr,
    SocketAddress,
} from "../../../lib/net/address.cp";
import { AddrFamily, SockType, Protocol, IpAddr } from "./types.cp";
import { LookupError, setErrOut } from "./err.cp";

const std = @import("std");

/// Hints argument to `getaddrinfo` (mirrors `dns_lookup::AddrInfoHints`).
pub struct AddrInfoHints {
    /// Bitmask arguments (`ai_flags`). 0 for none.
    pub flags: i32,
    /// Address family (`ai_family`). 0 for unspecified.
    pub address: i32,
    /// Socket type (`ai_socktype`). 0 for unspecified.
    pub socktype: i32,
    /// Protocol (`ai_protocol`). 0 for unspecified.
    pub protocol: i32,

    /// Generate a blank `AddrInfoHints` struct (all fields zero).
    pub static fn default(): AddrInfoHints {
        return AddrInfoHints {
            flags: 0,
            address: 0,
            socktype: 0,
            protocol: 0,
        };
    }

    /// Construct `AddrInfoHints` using typed enums (`AddrFamily`, `SockType`, `Protocol`).
    pub static fn init(
        flags: i32?,
        address: AddrFamily?,
        socktype: SockType?,
        protocol: Protocol?,
    ): AddrInfoHints {
        return AddrInfoHints {
            flags: if (flags != null) flags.? else 0,
            address: if (address != null) address.?.toCInt() else 0,
            socktype: if (socktype != null) socktype.?.toCInt() else 0,
            protocol: if (protocol != null) protocol.?.toCInt() else 0,
        };
    }

    /// Convert to a libc `std.c.addrinfo` hints struct.
    pub fn toCAddrInfo(): std.c.addrinfo {
        let ai: std.c.addrinfo = std.mem.zeroes(std.c.addrinfo);
        ai.flags = @bitCast(@as(u32, @intCast(_.flags)));
        ai.family = _.address;
        ai.socktype = _.socktype;
        ai.protocol = _.protocol;
        return ai;
    }

    pub fn eql(other: AddrInfoHints): bool {
        return _.flags == other.flags &&
            _.address == other.address &&
            _.socktype == other.socktype &&
            _.protocol == other.protocol;
    }
}

/// Socket information returned by `getaddrinfo` (mirrors `dns_lookup::AddrInfo`).
pub struct AddrInfo {
    pub flags: i32,
    pub address: i32,
    pub socktype: i32,
    pub protocol: i32,
    pub sockaddr: SocketAddress,
    pub canonname: ([]u8)?,

    /// Free any heap-allocated `canonname` owned by this `AddrInfo`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.canonname != null) {
            unsafe { alloc.free(_.canonname.?); }
            _.canonname = null;
        }
    }

    /// Return the IP address portion of `sockaddr`.
    pub fn ip(): IpAddr {
        return IpAddr.fromSocketAddress(_.sockaddr);
    }

    /// Return the port number of `sockaddr`.
    pub fn port(): u16 {
        return _.sockaddr.port;
    }
}

/// Convert a raw libc `sockaddr` pointer into a CP `SocketAddress`.
pub fn sockaddrToSocketAddress(sa: *const std.c.sockaddr, sa_len: std.c.socklen_t): !SocketAddress {
    const fam: u16 = sa.family;
    if (fam == std.c.AF.INET) {
        if (sa_len < @sizeOf(std.c.sockaddr.in)) return error.InvalidSockaddrLen;
        const sin: *const std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(sa)) };
        const ip_bytes: [4]u8 = @bitCast(sin.addr);
        const port_host: u16 = std.mem.bigToNative(u16, sin.port);
        return SocketAddress.v4(
            Ipv4Addr.init(ip_bytes[0], ip_bytes[1], ip_bytes[2], ip_bytes[3]),
            port_host,
        );
    }
    if (fam == std.c.AF.INET6) {
        if (sa_len < @sizeOf(std.c.sockaddr.in6)) return error.InvalidSockaddrLen;
        const sin6: *const std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(sa)) };
        const ip6 = IpAddr.fromV6Bytes(sin6.addr).v6_addr;
        const port_host: u16 = std.mem.bigToNative(u16, sin6.port);
        const flow_host: u32 = std.mem.bigToNative(u32, sin6.flowinfo);
        return SocketAddress.v6(ip6, port_host, flow_host, sin6.scope_id);
    }
    return error.UnknownAddressFamily;
}

/// Convert a CP `SocketAddress` into a libc `sockaddr.storage` and length.
pub fn socketAddressToSockaddr(sock: SocketAddress, out_storage: *std.c.sockaddr.storage): std.c.socklen_t {
    out_storage.* = std.mem.zeroes(std.c.sockaddr.storage);
    if (sock.family == AddressFamily.INET6) {
        let sin6: *std.c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(out_storage)) };
        sin6.family = std.c.AF.INET6;
        sin6.port = std.mem.nativeToBig(u16, sock.port);
        sin6.flowinfo = std.mem.nativeToBig(u32, sock.flowlabel);
        sin6.addr = IpAddr.fromV6(sock.ipv6).v6Bytes();
        sin6.scope_id = sock.scope_id;
        return @sizeOf(std.c.sockaddr.in6);
    }
    let sin: *std.c.sockaddr.in = unsafe { @ptrCast(@alignCast(out_storage)) };
    sin.family = std.c.AF.INET;
    sin.port = std.mem.nativeToBig(u16, sock.port);
    sin.addr = @bitCast(sock.ipv4.octets);
    return @sizeOf(std.c.sockaddr.in);
}

/// Iterator over the linked list returned by libc `getaddrinfo`.
/// Must call `deinit()` to release the underlying `freeaddrinfo` list.
pub struct AddrInfoIter {
    pub orig: (*std.c.addrinfo)?,
    pub cur: (*std.c.addrinfo)?,
    pub alloc: std.mem.Allocator,

    /// Release the libc `addrinfo` linked list. Safe to call multiple times.
    pub fn deinit(*_) {
        if (_.orig != null) {
            std.c.freeaddrinfo(_.orig.?);
            _.orig = null;
            _.cur = null;
        }
    }

    /// Yield the next `AddrInfo` entry, or `null` when exhausted.
    pub fn next(*_): !AddrInfo? {
        if (_.cur == null) return null;
        const node = _.cur.?;
        _.cur = node.next;

        if (node.addr == null) return error.NullSockaddr;
        const sock = try sockaddrToSocketAddress(node.addr.?, node.addrlen);
        let canon: ([]u8)? = null;
        if (node.canonname != null) {
            const cslice = std.mem.span(node.canonname.?);
            canon = try unsafe { _.alloc.dupe(u8, cslice) };
        }
        return AddrInfo {
            flags: 0,
            address: node.family,
            socktype: node.socktype,
            protocol: node.protocol,
            sockaddr: sock,
            canonname: canon,
        };
    }

    /// Collect all remaining `AddrInfo` entries into a slice owned by `alloc`.
    pub fn collect(*_): ![]AddrInfo {
        let list = std.ArrayList(AddrInfo).empty;
        errdefer {
            let j: usize = 0;
            while (j < list.items.len) {
                list.items[j].deinit(_.alloc);
                j += 1;
            }
            list.deinit(_.alloc);
        }
        while (item := try _.next()) {
            try list.append(_.alloc, item);
        }
        return list.toOwnedSlice(_.alloc);
    }
}

/// Free a slice of `AddrInfo` returned by `AddrInfoIter.collect()`.
pub fn freeAddrInfoSlice(alloc: std.mem.Allocator, items: []AddrInfo) {
    let i: usize = 0;
    while (i < items.len) {
        items[i].deinit(alloc);
        i += 1;
    }
    unsafe { alloc.free(items); }
}

/// Retrieve socket information for a host, service, or both via libc `getaddrinfo`.
/// Mirrors `dns_lookup::getaddrinfo`.
pub fn getaddrinfo(
    alloc: std.mem.Allocator,
    host: ([]const u8)?,
    service: ([]const u8)?,
    hints: AddrInfoHints?,
    err_out: *(LookupError?),
): !AddrInfoIter {
    if (host == null && service == null) {
        setErrOut(err_out, LookupError.fromIo("Either host or service must be supplied"));
        return error.MissingHostAndService;
    }

    let host_buf: ([]u8)? = null;
    defer {
        if (host_buf != null) unsafe { alloc.free(host_buf.?); }
    }
    if (host != null) {
        const hs = host.?;
        if (std.mem.indexOfScalar(u8, hs, 0) != null) {
            setErrOut(err_out, LookupError.fromIo("Interior nul byte in host"));
            return error.NulByteInInput;
        }
        let hb = try unsafe { alloc.alloc(u8, hs.len + 1) };
        @memcpy(hb[0..hs.len], hs);
        hb[hs.len] = 0;
        host_buf = hb;
    }

    let serv_buf: ([]u8)? = null;
    defer {
        if (serv_buf != null) unsafe { alloc.free(serv_buf.?); }
    }
    if (service != null) {
        const ss = service.?;
        if (std.mem.indexOfScalar(u8, ss, 0) != null) {
            setErrOut(err_out, LookupError.fromIo("Interior nul byte in service"));
            return error.NulByteInInput;
        }
        let sb = try unsafe { alloc.alloc(u8, ss.len + 1) };
        @memcpy(sb[0..ss.len], ss);
        sb[ss.len] = 0;
        serv_buf = sb;
    }

    let c_hints: std.c.addrinfo = if (hints != null) hints.?.toCAddrInfo() else std.mem.zeroes(std.c.addrinfo);
    let res: (*std.c.addrinfo)? = null;

    const c_host: ([*:0]const u8)? = if (host_buf != null) unsafe { @ptrCast(host_buf.?.ptr) } else null;
    const c_serv: ([*:0]const u8)? = if (serv_buf != null) unsafe { @ptrCast(serv_buf.?.ptr) } else null;

    const rc_eai = std.c.getaddrinfo(c_host, c_serv, &c_hints, &res);
    const rc_code: i32 = @intFromEnum(rc_eai);
    if (rc_code != 0) {
        setErrOut(err_out, LookupError.init(rc_code));
        return error.GetAddrInfoFailed;
    }

    return AddrInfoIter {
        orig: res,
        cur: res,
        alloc: alloc,
    };
}
