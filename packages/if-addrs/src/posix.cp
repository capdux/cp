// High-level POSIX/Linux interface enumeration (`getIfAddrs`, `getIfAddrsWithOptions`, `ifNameToIndex`).
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/lib.rs & src/posix.rs.

import {
    Ipv4Addr,
    Ipv6Addr,
} from "../../../lib/net/address.cp";
import {
    IfOperStatus,
    MacAddr,
    IpAddr,
    Ifv4Addr,
    Ifv6Addr,
    IfAddr,
    Interface,
    freeInterfaces,
    IFF_BROADCAST,
    IFF_POINTOPOINT,
    IFF_RUNNING,
} from "./types.cp";
import {
    ipv4NetmaskFromPrefix,
    ipv6NetmaskFromPrefix,
    ipv4Broadcast,
} from "./sockaddr.cp";
import {
    NetlinkLink,
    NetlinkAddr,
    NetlinkSocket,
    DumpOutcome,
    MAX_DUMP_ATTEMPTS,
} from "./netlink.cp";

const std = @import("std");

/// Filtering options for `getIfAddrsWithOptions`.
pub struct IfAddrsOptions {
    /// Include IPv6 link-local (`fe80::/10`) addresses (upstream `link-local` feature).
    pub include_link_local: bool,
    /// Only return interfaces whose operational status is `Up`.
    pub only_up: bool,
    /// Skip loopback interfaces (`127.0.0.0/8`, `::1`).
    pub skip_loopback: bool,
    /// Only return IPv4 addresses.
    pub only_ipv4: bool,
    /// Only return IPv6 addresses.
    pub only_ipv6: bool,

    pub static fn default(): IfAddrsOptions {
        return IfAddrsOptions {
            include_link_local: false,
            only_up: false,
            skip_loopback: false,
            only_ipv4: false,
            only_ipv6: false,
        };
    }

    pub static fn withLinkLocal(): IfAddrsOptions {
        let opt = IfAddrsOptions.default();
        opt.include_link_local = true;
        return opt;
    }
}

/// Determine `IfOperStatus` from POSIX interface flags (`IFF_RUNNING`).
pub fn operStatusFromFlags(flags: u32): IfOperStatus {
    if ((flags & IFF_RUNNING) != 0) return IfOperStatus.Up;
    return IfOperStatus.Unknown;
}

/// Determine point-to-point flag from POSIX interface flags (`IFF_POINTOPOINT`).
pub fn isP2pFromFlags(flags: u32): bool {
    return (flags & IFF_POINTOPOINT) != 0;
}

fn findLinkByIndex(links: []const NetlinkLink, index: u32): (*const NetlinkLink)? {
    let i: usize = 0;
    while (i < links.len) {
        if (links[i].index == index) return &links[i];
        i += 1;
    }
    return null;
}

/// Combine dumped `NetlinkLink` and `NetlinkAddr` lists into `[]Interface`.
pub fn buildInterfacesFromDump(
    alloc: std.mem.Allocator,
    links: []const NetlinkLink,
    addrs: []const NetlinkAddr,
    opts: IfAddrsOptions,
): ![]Interface {
    let out = std.ArrayList(Interface).empty;
    errdefer {
        let j: usize = 0;
        while (j < out.items.len) {
            out.items[j].deinit(alloc);
            j += 1;
        }
        out.deinit(alloc);
    }

    let i: usize = 0;
    while (i < addrs.len) {
        const na = addrs[i];
        i += 1;

        const ip_opt = na.primaryIp();
        if (ip_opt == null) continue;
        const ip = ip_opt.?;

        if (!opts.include_link_local && ip.isV6() && ip.isLinkLocal()) continue;
        if (opts.only_ipv4 && ip.isV6()) continue;
        if (opts.only_ipv6 && ip.isV4()) continue;
        if (opts.skip_loopback && ip.isLoopback()) continue;

        const link_opt = findLinkByIndex(links, na.index);
        let flags: u32 = 0;
        let oper = IfOperStatus.Unknown;
        let mac: MacAddr? = null;
        let name_src: []const u8 = "";

        if (link_opt != null) {
            const lk = link_opt.?;
            flags = lk.flags;
            oper = lk.oper_status;
            mac = lk.mac_addr;
            name_src = lk.name;
        }
        if (na.label != null && na.label.?.len > 0) {
            name_src = na.label.?;
        }
        if (name_src.len == 0) continue;

        if (opts.only_up && oper != IfOperStatus.Up) continue;

        const if_addr = makeIfAddrFromNetlink(ip, na.prefixlen, flags, na.broadcast);

        const owned_name = try unsafe { alloc.dupe(u8, name_src) };
        const idx_opt: u32? = if (na.index == 0) null else na.index;
        try out.append(alloc, Interface {
            name: owned_name,
            addr: if_addr,
            index: idx_opt,
            oper_status: oper,
            is_p2p: isP2pFromFlags(flags),
            mac_addr: mac,
        });
    }

    return out.toOwnedSlice(alloc);
}

fn freeNetlinkDump(alloc: std.mem.Allocator, links: *std.ArrayList(NetlinkLink), addrs: *std.ArrayList(NetlinkAddr)) {
    let i: usize = 0;
    while (i < links.items.len) {
        links.items[i].deinit(alloc);
        i += 1;
    }
    links.deinit(alloc);

    let j: usize = 0;
    while (j < addrs.items.len) {
        addrs.items[j].deinit(alloc);
        j += 1;
    }
    addrs.deinit(alloc);
}

/// Get a list of all network interfaces on this host with custom filtering options.
/// Caller owns the returned slice and must release it with `freeInterfaces(alloc, list)`.
pub fn getIfAddrsWithOptions(alloc: std.mem.Allocator, opts: IfAddrsOptions): ![]Interface {
    let sock = try NetlinkSocket.open(0);
    defer sock.close();

    let attempt: usize = 0;
    while (attempt < MAX_DUMP_ATTEMPTS) {
        attempt += 1;
        let links = std.ArrayList(NetlinkLink).empty;
        let addrs = std.ArrayList(NetlinkAddr).empty;
        defer freeNetlinkDump(alloc, &links, &addrs);

        const link_res = sock.dumpLinks(alloc, &links) catch DumpOutcome { consistent: true };
        if (!link_res.consistent) continue;

        const addr_res = try sock.dumpAddrs(alloc, &addrs);
        if (!addr_res.consistent) continue;

        return buildInterfacesFromDump(alloc, links.items, addrs.items, opts);
    }
    return error.NetlinkDumpInterrupted;
}

fn makeIfAddrFromNetlink(ip: IpAddr, prefixlen: u8, flags: u32, broadcast: IpAddr?): IfAddr {
    if (!ip.is_v6) {
        const mask = ipv4NetmaskFromPrefix(prefixlen);
        let bcast: Ipv4Addr? = null;
        if ((flags & IFF_BROADCAST) != 0) {
            if (broadcast != null && !broadcast.?.is_v6) {
                bcast = broadcast.?.v4;
            } else {
                bcast = ipv4Broadcast(ip.v4, mask);
            }
        }
        return IfAddr.makeV4(Ifv4Addr {
            ip: ip.v4,
            netmask: mask,
            prefixlen: prefixlen,
            broadcast: bcast,
        });
    }
    const mask6 = ipv6NetmaskFromPrefix(prefixlen);
    let bcast6: Ipv6Addr? = null;
    if ((flags & IFF_BROADCAST) != 0 && broadcast != null && broadcast.?.is_v6) {
        bcast6 = broadcast.?.v6;
    }
    return IfAddr.makeV6(Ifv6Addr {
        ip: ip.v6,
        netmask: mask6,
        prefixlen: prefixlen,
        broadcast: bcast6,
    });
}

/// Get a list of all network interfaces on this host (`if_addrs::get_if_addrs`).
/// Caller owns the returned slice and must release it with `freeInterfaces(alloc, list)`.
pub fn getIfAddrs(alloc: std.mem.Allocator): ![]Interface {
    return getIfAddrsWithOptions(alloc, IfAddrsOptions.default());
}

/// Look up an interface index by name using the live interface table.
pub fn ifNameToIndex(alloc: std.mem.Allocator, name: []const u8): !u32? {
    const list = try getIfAddrsWithOptions(alloc, IfAddrsOptions.withLinkLocal());
    defer freeInterfaces(alloc, list);
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i].name, name)) {
            return list[i].index;
        }
        i += 1;
    }
    return null;
}
