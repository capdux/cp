// High-level `lookupHost` and `lookupAddr` DNS resolution APIs.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/lookup.rs.

import { IpAddr, SockType, AddrFamily, NI_NAMEREQD, NI_NUMERICSERV } from "./types.cp";
import { LookupError } from "./err.cp";
import { AddrInfoHints, getaddrinfo } from "./addrinfo.cp";
import { getnameinfo } from "./nameinfo.cp";

const std = @import("std");

/// Look up all IP addresses for a given hostname via DNS (`lookup_host`).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn lookupHost(
    alloc: std.mem.Allocator,
    host: []const u8,
    err_out: *(LookupError?),
): ![]IpAddr {
    let hints = AddrInfoHints.default();
    hints.socktype = SockType.Stream.toCInt();

    let iter = try getaddrinfo(alloc, host, null, hints, err_out);
    defer iter.deinit();

    let ips = std.ArrayList(IpAddr).empty;
    errdefer ips.deinit(alloc);

    while (entry := try iter.next()) {
        let item = entry;
        defer item.deinit(alloc);
        try ips.append(alloc, item.ip());
    }
    return ips.toOwnedSlice(alloc);
}

/// Look up only IPv4 addresses for a given hostname.
pub fn lookupHostV4(
    alloc: std.mem.Allocator,
    host: []const u8,
    err_out: *(LookupError?),
): ![]IpAddr {
    const hints = AddrInfoHints.init(null, AddrFamily.Inet, SockType.Stream, null);
    let iter = try getaddrinfo(alloc, host, null, hints, err_out);
    defer iter.deinit();

    let ips = std.ArrayList(IpAddr).empty;
    errdefer ips.deinit(alloc);

    while (entry := try iter.next()) {
        let item = entry;
        defer item.deinit(alloc);
        try ips.append(alloc, item.ip());
    }
    return ips.toOwnedSlice(alloc);
}

/// Look up only IPv6 addresses for a given hostname.
pub fn lookupHostV6(
    alloc: std.mem.Allocator,
    host: []const u8,
    err_out: *(LookupError?),
): ![]IpAddr {
    const hints = AddrInfoHints.init(null, AddrFamily.Inet6, SockType.Stream, null);
    let iter = try getaddrinfo(alloc, host, null, hints, err_out);
    defer iter.deinit();

    let ips = std.ArrayList(IpAddr).empty;
    errdefer ips.deinit(alloc);

    while (entry := try iter.next()) {
        let item = entry;
        defer item.deinit(alloc);
        try ips.append(alloc, item.ip());
    }
    return ips.toOwnedSlice(alloc);
}

/// Reverse-lookup the hostname for a given `IpAddr` via DNS (`lookup_addr`).
/// Caller owns the returned hostname slice and must free it with `alloc.free(...)`.
pub fn lookupAddr(
    alloc: std.mem.Allocator,
    addr: IpAddr,
    err_out: *(LookupError?),
): ![]u8 {
    const sock = addr.toSocketAddress(0);
    const flags: i32 = NI_NUMERICSERV | NI_NAMEREQD;
    let info = try getnameinfo(alloc, sock, flags, err_out);
    unsafe { alloc.free(info.service); }
    return info.host;
}
