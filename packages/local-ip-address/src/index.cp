// Source: crates.io/local-ip-address@0.6.15 (https://github.com/LeoBorai/local-ip-address, MIT OR Apache-2.0) | Upstream LOC: 1382 -> CP LOC: 1227 (88.8%)
//
// Retrieve the local machine's IPv4/IPv6 addresses, broadcast IP, and network interface table.
// Reuses CP standard library `cap:fs` for `/proc/net/*` inspection alongside native Linux RTNETLINK.

const std = @import("std");

export {
    LocalIpError,
    errorDescription,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    NetIfa,
    NetIfaList,
} from "./ip.cp";

export {
    AF_INET_VAL,
    AF_INET6_VAL,
    AF_UNSPEC_VAL,
    NLM_F_REQUEST,
    NLM_F_DUMP,
    NLMSG_DONE,
    NLMSG_ERROR,
    RTM_NEWLINK,
    RTM_GETLINK,
    RTM_NEWADDR,
    RTM_GETADDR,
    RTM_NEWROUTE,
    RTM_GETROUTE,
    nlAlign,
    NlMsgHdr,
    IfAddrMsg,
    IfInfoMsg,
    RtMsg,
    LinkEntry,
    decodeNlMsgHdr,
    encodeNlMsgHdr,
    decodeIfAddrMsg,
    decodeIfInfoMsg,
    parseNetlinkLinksBuf,
    parseNetlinkAddrsBuf,
    parseNetlinkRoutePrefSrc,
    netlinkListAfinetNetifasInfo,
    netlinkRouteLocalIp,
} from "./netlink.cp";

export {
    RouteEntry,
    RouteTable,
    parseProcNetIfInet6,
    parseProcNetRoute,
    procfsReadIpv6Interfaces,
    procfsDefaultRouteIface,
} from "./procfs.cp";

import { IpAddr, NetIfa, NetIfaList, LocalIpError } from "./ip.cp";
import { AF_INET_VAL, AF_INET6_VAL, RT_SCOPE_UNIVERSE, netlinkListAfinetNetifasInfo, netlinkRouteLocalIp } from "./netlink.cp";
import { procfsReadIpv6Interfaces, procfsDefaultRouteIface } from "./procfs.cp";

/// Select the primary local IPv4 address from a list of `NetIfa` entries
/// (preferring non-loopback, non-mobile-data, global scope IPv4 addresses).
pub fn selectLocalIpv4(ifas: []const NetIfa, preferred_iface: ([]const u8)?): IpAddr? {
    if (pref := preferred_iface) {
        for (ifa of ifas) {
            if (!ifa.is_loopback && ifa.addr.isIpv4() && !ifa.isMobileData() && std.mem.eql(u8, ifa.name, pref)) {
                return ifa.addr;
            }
        }
    }
    for (ifa of ifas) {
        if (!ifa.is_loopback && ifa.addr.isIpv4() && !ifa.isMobileData() && ifa.scope == RT_SCOPE_UNIVERSE) {
            return ifa.addr;
        }
    }
    for (ifa of ifas) {
        if (!ifa.is_loopback && ifa.addr.isIpv4() && !ifa.isMobileData()) {
            return ifa.addr;
        }
    }
    return null;
}

/// Select the primary local IPv6 address from a list of `NetIfa` entries
/// (preferring non-loopback, non-mobile-data, global scope IPv6 addresses).
pub fn selectLocalIpv6(ifas: []const NetIfa, preferred_iface: ([]const u8)?): IpAddr? {
    if (pref := preferred_iface) {
        for (ifa of ifas) {
            if (!ifa.is_loopback && ifa.addr.isIpv6() && !ifa.isMobileData() && ifa.scope == RT_SCOPE_UNIVERSE && std.mem.eql(u8, ifa.name, pref)) {
                return ifa.addr;
            }
        }
    }
    for (ifa of ifas) {
        if (!ifa.is_loopback && ifa.addr.isIpv6() && !ifa.isMobileData() && ifa.scope == RT_SCOPE_UNIVERSE) {
            return ifa.addr;
        }
    }
    for (ifa of ifas) {
        if (!ifa.is_loopback && ifa.addr.isIpv6() && !ifa.isMobileData()) {
            return ifa.addr;
        }
    }
    return null;
}

/// Select the broadcast IPv4 address matching `pref_ip` (or the first global broadcast address).
pub fn selectBroadcastIpv4(ifas: []const NetIfa, pref_ip: IpAddr?): IpAddr? {
    let fallback: IpAddr? = null;
    for (ifa of ifas) {
        if (bcast := ifa.broadcast) {
            if (pref := pref_ip) {
                if (ifa.addr.eql(pref)) return bcast;
            }
            if (fallback == null && ifa.scope == RT_SCOPE_UNIVERSE) {
                fallback = bcast;
            }
        }
    }
    return fallback;
}

/// Retrieve all available network interfaces (`AF_INET` and `AF_INET6`) with full metadata.
pub fn list_afinet_netifas_info(alloc: std.mem.Allocator): LocalIpError!NetIfaList {
    return netlinkListAfinetNetifasInfo(alloc) catch {
        return procfsReadIpv6Interfaces(alloc);
    };
}

/// Retrieve all available network interfaces (`AF_INET` and `AF_INET6`), matching `local_ip_address::list_afinet_netifas`.
pub fn list_afinet_netifas(alloc: std.mem.Allocator): LocalIpError!NetIfaList {
    return list_afinet_netifas_info(alloc);
}

/// Retrieve the local IPv4 address of the machine (`AF_INET`), matching `local_ip_address::local_ip`.
pub fn local_ip(): LocalIpError!IpAddr {
    if (ip := netlinkRouteLocalIp(AF_INET_VAL) catch null) {
        return ip;
    }
    let alloc = std.heap.page_allocator;
    let ifas = try list_afinet_netifas_info(alloc);
    defer ifas.deinit(alloc);
    let pref_iface = procfsDefaultRouteIface(alloc) catch null;
    defer if (p := pref_iface) unsafe { alloc.free(p); }
    return selectLocalIpv4(ifas.items, pref_iface) orelse error.LocalIpAddressNotFound;
}

/// Retrieve the local IPv6 address of the machine (`AF_INET6`), matching `local_ip_address::local_ipv6`.
pub fn local_ipv6(): LocalIpError!IpAddr {
    if (ip := netlinkRouteLocalIp(AF_INET6_VAL) catch null) {
        return ip;
    }
    let alloc = std.heap.page_allocator;
    let ifas = try list_afinet_netifas_info(alloc);
    defer ifas.deinit(alloc);
    let pref_iface = procfsDefaultRouteIface(alloc) catch null;
    defer if (p := pref_iface) unsafe { alloc.free(p); }
    return selectLocalIpv6(ifas.items, pref_iface) orelse error.LocalIpAddressNotFound;
}

/// Retrieve the local broadcast IPv4 address of the machine, matching `local_ip_address::linux::local_broadcast_ip`.
pub fn local_broadcast_ip(): LocalIpError!IpAddr {
    let alloc = std.heap.page_allocator;
    let pref_ip: IpAddr? = local_ip() catch null;
    let ifas = try list_afinet_netifas_info(alloc);
    defer ifas.deinit(alloc);
    return selectBroadcastIpv4(ifas.items, pref_ip) orelse error.LocalIpAddressNotFound;
}

/// CamelCase aliases for ergonomic CP usage.
pub fn localIp(): LocalIpError!IpAddr { return local_ip(); }
pub fn localIpv6(): LocalIpError!IpAddr { return local_ipv6(); }
pub fn localBroadcastIp(): LocalIpError!IpAddr { return local_broadcast_ip(); }
pub fn listAfinetNetifas(alloc: std.mem.Allocator): LocalIpError!NetIfaList { return list_afinet_netifas(alloc); }
pub fn listAfinetNetifasInfo(alloc: std.mem.Allocator): LocalIpError!NetIfaList { return list_afinet_netifas_info(alloc); }
