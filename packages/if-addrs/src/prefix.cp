// Prefix-matching netmask/broadcast resolution and interface query helpers.
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/lib.rs & src/windows.rs.

import {
    Ipv4Addr,
    Ipv6Addr,
} from "../../../lib/net/address.cp";
import {
    IfOperStatus,
    MacAddr,
    Interface,
    ipv4Eql,
    ipv6Eql,
} from "./types.cp";
import { ipv4Broadcast } from "./sockaddr.cp";

const std = @import("std");

/// An IPv4 on-link prefix entry (mirrors Windows `IP_ADAPTER_PREFIX` for IPv4).
pub struct Ipv4Prefix {
    pub address: Ipv4Addr,
    pub prefix_length: u8,
}

/// An IPv6 on-link prefix entry (mirrors Windows `IP_ADAPTER_PREFIX` for IPv6).
pub struct Ipv6Prefix {
    pub address: Ipv6Addr,
    pub prefix_length: u8,
}

/// Resolved IPv4 netmask and broadcast address from prefix matching.
pub struct ResolvedV4Mask {
    pub netmask: Ipv4Addr,
    pub broadcast: Ipv4Addr,
}

/// Match an IPv4 address against a list of on-link prefixes and derive the matching netmask
/// and broadcast address (1:1 port of the bit-by-bit prefix loop in `if-addrs` `lib.rs`).
pub fn resolveIpv4Prefix(ip: Ipv4Addr, prefixes: []const Ipv4Prefix): ResolvedV4Mask? {
    let p_idx: usize = 0;
    while (p_idx < prefixes.len) {
        const pref = prefixes[p_idx];
        p_idx += 1;

        const plen: usize = @as(usize, if (pref.prefix_length > 32) 32 else pref.prefix_length);
        let netmask: [4]u8 = [0, 0, 0, 0];
        let matched = true;
        const nbytes: usize = (plen + 7) / 8;

        let n: usize = 0;
        while (n < nbytes && matched) {
            const x_byte = ip.octets[n];
            const y_byte = pref.address.octets[n];
            let m: usize = 0;
            while (m < 8) {
                if ((n * 8) + m >= plen) break;
                const bit: u8 = @as(u8, 1) << (7 - m);
                if ((x_byte & bit) == (y_byte & bit)) {
                    netmask[n] |= bit;
                } else {
                    matched = false;
                    break;
                }
                m += 1;
            }
            n += 1;
        }

        if (matched) {
            const mask_addr = Ipv4Addr.init(netmask[0], netmask[1], netmask[2], netmask[3]);
            return ResolvedV4Mask {
                netmask: mask_addr,
                broadcast: ipv4Broadcast(ip, mask_addr),
            };
        }
    }
    return null;
}

/// Match an IPv6 address against a list of on-link prefixes and derive the matching netmask
/// (1:1 port of the 16-bit segment prefix loop in `if-addrs` `lib.rs`).
pub fn resolveIpv6Prefix(ip: Ipv6Addr, prefixes: []const Ipv6Prefix): Ipv6Addr? {
    let p_idx: usize = 0;
    while (p_idx < prefixes.len) {
        const pref = prefixes[p_idx];
        p_idx += 1;

        const plen: usize = @as(usize, if (pref.prefix_length > 128) 128 else pref.prefix_length);
        let netmask: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        let matched = true;
        const nwords: usize = (plen + 15) / 16;

        let n: usize = 0;
        while (n < nwords && matched) {
            const x_word = ip.segments[n];
            const y_word = pref.address.segments[n];
            let m: usize = 0;
            while (m < 16) {
                if ((n * 16) + m >= plen) break;
                const bit: u16 = @as(u16, 1) << (15 - m);
                if ((x_word & bit) == (y_word & bit)) {
                    netmask[n] |= bit;
                } else {
                    matched = false;
                    break;
                }
                m += 1;
            }
            n += 1;
        }

        if (matched) {
            return Ipv6Addr { segments: netmask };
        }
    }
    return null;
}

/// Find the first interface with the given name.
pub fn findByName(ifaces: []const Interface, name: []const u8): (*const Interface)? {
    let i: usize = 0;
    while (i < ifaces.len) {
        if (std.mem.eql(u8, ifaces[i].name, name)) return &ifaces[i];
        i += 1;
    }
    return null;
}

/// Find the first interface with the given OS index.
pub fn findByIndex(ifaces: []const Interface, index: u32): (*const Interface)? {
    let i: usize = 0;
    while (i < ifaces.len) {
        if (ifaces[i].index != null && ifaces[i].index.? == index) return &ifaces[i];
        i += 1;
    }
    return null;
}

/// Count how many interfaces in `ifaces` are operationally `Up`.
pub fn countOperUp(ifaces: []const Interface): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < ifaces.len) {
        if (ifaces[i].isOperUp()) n += 1;
        i += 1;
    }
    return n;
}

/// Count how many IPv4 interfaces are present in `ifaces`.
pub fn countIpv4(ifaces: []const Interface): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < ifaces.len) {
        if (ifaces[i].addr.isV4()) n += 1;
        i += 1;
    }
    return n;
}

/// Count how many IPv6 interfaces are present in `ifaces`.
pub fn countIpv6(ifaces: []const Interface): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < ifaces.len) {
        if (ifaces[i].addr.isV6()) n += 1;
        i += 1;
    }
    return n;
}

/// Check whether `ifaces` contains any loopback interface (`127.0.0.1` or `::1`).
pub fn hasLoopback(ifaces: []const Interface): bool {
    let i: usize = 0;
    while (i < ifaces.len) {
        if (ifaces[i].isLoopback()) return true;
        i += 1;
    }
    return false;
}

/// Format a human-readable summary line for an `Interface` (e.g. `lo: 127.0.0.1/8 [Up]`).
pub fn formatInterfaceSummary(alloc: std.mem.Allocator, iface: Interface): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, iface.name);
    try out.appendSlice(alloc, ": ");

    let tmp: [64]u8 = undefined;
    if (iface.addr.isV4()) {
        const o = iface.addr.v4.ip.octets;
        const s = try std.fmt.bufPrint(
            tmp[0..],
            "{d}.{d}.{d}.{d}/{d}",
            .{ o[0], o[1], o[2], o[3], iface.addr.v4.prefixlen },
        );
        try out.appendSlice(alloc, s);
    } else {
        const g = iface.addr.v6.ip.segments;
        const s = try std.fmt.bufPrint(
            tmp[0..],
            "{x}:{x}:{x}:{x}:{x}:{x}:{x}:{x}/{d}",
            .{ g[0], g[1], g[2], g[3], g[4], g[5], g[6], g[7], iface.addr.v6.prefixlen },
        );
        try out.appendSlice(alloc, s);
    }

    try out.appendSlice(alloc, " [");
    try out.appendSlice(alloc, iface.oper_status.name());
    try out.appendSlice(alloc, "]");
    if (iface.mac_addr != null) {
        let mbuf: [17]u8 = undefined;
        const ms = iface.mac_addr.?.formatBuf(&mbuf);
        try out.appendSlice(alloc, " mac=");
        try out.appendSlice(alloc, ms);
    }
    return out.toOwnedSlice(alloc);
}
