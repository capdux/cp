// packages/local-ip-address/src/netlink.cp — Linux RTNETLINK (AF_NETLINK / NETLINK_ROUTE) engine

const std = @import("std");
import { Ipv4Addr, Ipv6Addr, IpAddr, NetIfa, NetIfaList, LocalIpError } from "./ip.cp";

// Linux Netlink protocol constants
pub const AF_INET_VAL: u8 = 2;
pub const AF_INET6_VAL: u8 = 10;
pub const AF_UNSPEC_VAL: u8 = 0;

pub const NLM_F_REQUEST: u16 = 0x0001;
pub const NLM_F_MULTI: u16 = 0x0002;
pub const NLM_F_ROOT: u16 = 0x0100;
pub const NLM_F_MATCH: u16 = 0x0200;
pub const NLM_F_DUMP: u16 = NLM_F_ROOT | NLM_F_MATCH;

pub const NLMSG_NOOP: u16 = 1;
pub const NLMSG_ERROR: u16 = 2;
pub const NLMSG_DONE: u16 = 3;

pub const RTM_NEWLINK: u16 = 16;
pub const RTM_GETLINK: u16 = 18;
pub const RTM_NEWADDR: u16 = 20;
pub const RTM_GETADDR: u16 = 22;
pub const RTM_NEWROUTE: u16 = 24;
pub const RTM_GETROUTE: u16 = 26;

pub const IFLA_IFNAME: u16 = 3;
pub const IFA_ADDRESS: u16 = 1;
pub const IFA_LOCAL: u16 = 2;
pub const IFA_LABEL: u16 = 3;
pub const IFA_BROADCAST: u16 = 4;

pub const RTA_DST: u16 = 1;
pub const RTA_OIF: u16 = 4;
pub const RTA_PREFSRC: u16 = 7;

pub const RT_SCOPE_UNIVERSE: u8 = 0;
pub const RT_SCOPE_LINK: u8 = 253;
pub const RT_SCOPE_HOST: u8 = 254;

pub const IFF_LOOPBACK: u32 = 0x8;

/// 4-byte Netlink message/attribute alignment helper (`NLMSG_ALIGN` / `RTA_ALIGN`).
pub fn nlAlign(len: usize): usize {
    return (len + 3) & ~@as(usize, 3);
}

/// Decoded Netlink message header (`struct nlmsghdr`, 16 bytes).
pub struct NlMsgHdr {
    pub nlmsg_len: u32,
    pub nlmsg_type: u16,
    pub nlmsg_flags: u16,
    pub nlmsg_seq: u32,
    pub nlmsg_pid: u32,
}

/// Decoded RTNETLINK interface address message (`struct ifaddrmsg`, 8 bytes).
pub struct IfAddrMsg {
    pub ifa_family: u8,
    pub ifa_prefixlen: u8,
    pub ifa_flags: u8,
    pub ifa_scope: u8,
    pub ifa_index: u32,
}

/// Decoded RTNETLINK interface link message (`struct ifinfomsg`, 16 bytes).
pub struct IfInfoMsg {
    pub ifi_family: u8,
    pub ifi_type: u16,
    pub ifi_index: i32,
    pub ifi_flags: u32,
    pub ifi_change: u32,
}

/// Decoded RTNETLINK route message (`struct rtmsg`, 12 bytes).
pub struct RtMsg {
    pub rtm_family: u8,
    pub rtm_dst_len: u8,
    pub rtm_src_len: u8,
    pub rtm_tos: u8,
    pub rtm_table: u8,
    pub rtm_protocol: u8,
    pub rtm_scope: u8,
    pub rtm_type: u8,
    pub rtm_flags: u32,
}

/// Decoded Netlink link entry mapping `if_index` -> interface name & loopback flag.
pub struct LinkEntry {
    pub if_index: u32,
    pub name: []u8,
    pub is_loopback: bool,
}

fn readU16Le(buf: []const u8, off: usize): u16 {
    return @as(u16, buf[off]) | (@as(u16, buf[off + 1]) << 8);
}

fn readU32Le(buf: []const u8, off: usize): u32 {
    return @as(u32, buf[off])
        | (@as(u32, buf[off + 1]) << 8)
        | (@as(u32, buf[off + 2]) << 16)
        | (@as(u32, buf[off + 3]) << 24);
}

fn writeU16Le(buf: []u8, off: usize, val: u16) {
    buf[off] = @intCast(val & 0xFF);
    buf[off + 1] = @intCast((val >> 8) & 0xFF);
}

fn writeU32Le(buf: []u8, off: usize, val: u32) {
    buf[off] = @intCast(val & 0xFF);
    buf[off + 1] = @intCast((val >> 8) & 0xFF);
    buf[off + 2] = @intCast((val >> 16) & 0xFF);
    buf[off + 3] = @intCast((val >> 24) & 0xFF);
}

/// Decode an `NlMsgHdr` from the start of `buf`.
pub fn decodeNlMsgHdr(buf: []const u8): NlMsgHdr? {
    if (buf.len < 16) return null;
    return NlMsgHdr {
        nlmsg_len: readU32Le(buf, 0),
        nlmsg_type: readU16Le(buf, 4),
        nlmsg_flags: readU16Le(buf, 6),
        nlmsg_seq: readU32Le(buf, 8),
        nlmsg_pid: readU32Le(buf, 12),
    };
}

/// Encode an `NlMsgHdr` into `buf[0..16]`.
pub fn encodeNlMsgHdr(buf: []u8, hdr: NlMsgHdr) {
    writeU32Le(buf, 0, hdr.nlmsg_len);
    writeU16Le(buf, 4, hdr.nlmsg_type);
    writeU16Le(buf, 6, hdr.nlmsg_flags);
    writeU32Le(buf, 8, hdr.nlmsg_seq);
    writeU32Le(buf, 12, hdr.nlmsg_pid);
}

/// Decode an `IfAddrMsg` from `buf[0..8]`.
pub fn decodeIfAddrMsg(buf: []const u8): IfAddrMsg? {
    if (buf.len < 8) return null;
    return IfAddrMsg {
        ifa_family: buf[0],
        ifa_prefixlen: buf[1],
        ifa_flags: buf[2],
        ifa_scope: buf[3],
        ifa_index: readU32Le(buf, 4),
    };
}

/// Decode an `IfInfoMsg` from `buf[0..16]`.
pub fn decodeIfInfoMsg(buf: []const u8): IfInfoMsg? {
    if (buf.len < 16) return null;
    return IfInfoMsg {
        ifi_family: buf[0],
        ifi_type: readU16Le(buf, 2),
        ifi_index: @bitCast(readU32Le(buf, 4)),
        ifi_flags: readU32Le(buf, 8),
        ifi_change: readU32Le(buf, 12),
    };
}

/// Parse all `RTM_NEWLINK` messages from a raw Netlink response buffer.
pub fn parseNetlinkLinksBuf(alloc: std.mem.Allocator, buf: []const u8, out: *std.ArrayList(LinkEntry)): LocalIpError!bool {
    let off: usize = 0;
    let saw_done = false;

    while (off + 16 <= buf.len) {
        let hdr = decodeNlMsgHdr(buf[off..]) orelse break;
        let msg_len: usize = @intCast(hdr.nlmsg_len);
        if (msg_len < 16 || off + msg_len > buf.len) break;

        if (hdr.nlmsg_type == NLMSG_DONE) {
            saw_done = true;
            break;
        }
        if (hdr.nlmsg_type == NLMSG_ERROR) {
            return error.StrategyError;
        }
        if (hdr.nlmsg_type == RTM_NEWLINK && msg_len >= 32) {
            let info = decodeIfInfoMsg(buf[(off + 16)..]) orelse break;
            let attr_off: usize = off + 32;
            let msg_end: usize = off + msg_len;
            while (attr_off + 4 <= msg_end) {
                let rta_len: usize = @intCast(readU16Le(buf, attr_off));
                let rta_type: u16 = readU16Le(buf, attr_off + 2) & 0x3FFF;
                if (rta_len < 4 || attr_off + rta_len > msg_end) break;
                if (rta_type == IFLA_IFNAME && rta_len > 4) {
                    let raw = buf[(attr_off + 4)..(attr_off + rta_len)];
                    let trimmed = std.mem.trimEnd(u8, raw, "\x00");
                    let name_copy = unsafe { alloc.dupe(u8, trimmed) } catch return error.OutOfMemory;
                    out.append(alloc, LinkEntry {
                        if_index: @intCast(info.ifi_index),
                        name: name_copy,
                        is_loopback: (info.ifi_flags & IFF_LOOPBACK) != 0,
                    }) catch return error.OutOfMemory;
                }
                let step = nlAlign(rta_len);
                if (step == 0) break;
                attr_off += step;
            }
        }

        let aligned = nlAlign(msg_len);
        if (aligned == 0) break;
        off += aligned;
    }

    return saw_done;
}

/// Parse all `RTM_NEWADDR` messages from a raw Netlink response buffer into `NetIfa` records.
pub fn parseNetlinkAddrsBuf(
    alloc: std.mem.Allocator,
    buf: []const u8,
    links: []const LinkEntry,
    out: *std.ArrayList(NetIfa),
): LocalIpError!bool {
    let off: usize = 0;
    let saw_done = false;

    while (off + 16 <= buf.len) {
        let hdr = decodeNlMsgHdr(buf[off..]) orelse break;
        let msg_len: usize = @intCast(hdr.nlmsg_len);
        if (msg_len < 16 || off + msg_len > buf.len) break;

        if (hdr.nlmsg_type == NLMSG_DONE) {
            saw_done = true;
            break;
        }
        if (hdr.nlmsg_type == NLMSG_ERROR) {
            return error.StrategyError;
        }
        if (hdr.nlmsg_type == RTM_NEWADDR && msg_len >= 24) {
            let msg = decodeIfAddrMsg(buf[(off + 16)..]) orelse break;
            if (msg.ifa_family == AF_INET_VAL || msg.ifa_family == AF_INET6_VAL) {
                let attr_off: usize = off + 24;
                let msg_end: usize = off + msg_len;
                let addr_opt: IpAddr? = null;
                let local_opt: IpAddr? = null;
                let bcast_opt: IpAddr? = null;
                let label_slice: ([]const u8)? = null;

                while (attr_off + 4 <= msg_end) {
                    let rta_len: usize = @intCast(readU16Le(buf, attr_off));
                    let rta_type: u16 = readU16Le(buf, attr_off + 2) & 0x3FFF;
                    if (rta_len < 4 || attr_off + rta_len > msg_end) break;
                    let payload = buf[(attr_off + 4)..(attr_off + rta_len)];

                    if (rta_type == IFA_LOCAL || rta_type == IFA_ADDRESS) {
                        if (msg.ifa_family == AF_INET_VAL && payload.len >= 4) {
                            let ip = IpAddr { .V4 = Ipv4Addr.fromBeBytes([payload[0], payload[1], payload[2], payload[3]]) };
                            if (rta_type == IFA_LOCAL) { local_opt = ip; } else { addr_opt = ip; }
                        } else if (msg.ifa_family == AF_INET6_VAL && payload.len >= 16) {
                            let bytes: [16]u8 = undefined;
                            @memcpy(&bytes, payload[0..16]);
                            let ip = IpAddr { .V6 = Ipv6Addr.fromBytes(bytes) };
                            if (rta_type == IFA_LOCAL) { local_opt = ip; } else { addr_opt = ip; }
                        }
                    } else if (rta_type == IFA_BROADCAST && msg.ifa_family == AF_INET_VAL && payload.len >= 4) {
                        bcast_opt = IpAddr { .V4 = Ipv4Addr.fromBeBytes([payload[0], payload[1], payload[2], payload[3]]) };
                    } else if (rta_type == IFA_LABEL && payload.len > 0) {
                        label_slice = std.mem.trimEnd(u8, payload, "\x00");
                    }

                    let step = nlAlign(rta_len);
                    if (step == 0) break;
                    attr_off += step;
                }

                let chosen_opt = local_opt orelse addr_opt;
                if (chosen := chosen_opt) {
                    let resolved_name: []const u8 = "unknown";
                    let is_lo = chosen.isLoopback();
                    if (lbl := label_slice) {
                        resolved_name = lbl;
                    } else {
                        for (lnk of links) {
                            if (lnk.if_index == msg.ifa_index) {
                                resolved_name = lnk.name;
                                is_lo = lnk.is_loopback || is_lo;
                                break;
                            }
                        }
                    }
                    let name_copy = unsafe { alloc.dupe(u8, resolved_name) } catch return error.OutOfMemory;
                    out.append(alloc, NetIfa {
                        name: name_copy,
                        addr: chosen,
                        broadcast: bcast_opt,
                        prefix_len: msg.ifa_prefixlen,
                        scope: msg.ifa_scope,
                        if_index: msg.ifa_index,
                        is_loopback: is_lo,
                    }) catch return error.OutOfMemory;
                }
            }
        }

        let aligned = nlAlign(msg_len);
        if (aligned == 0) break;
        off += aligned;
    }

    return saw_done;
}

/// Parse `RTA_PREFSRC` from a `RTM_NEWROUTE` response buffer.
pub fn parseNetlinkRoutePrefSrc(buf: []const u8, family: u8): IpAddr? {
    let off: usize = 0;
    while (off + 16 <= buf.len) {
        let hdr = decodeNlMsgHdr(buf[off..]) orelse break;
        let msg_len: usize = @intCast(hdr.nlmsg_len);
        if (msg_len < 16 || off + msg_len > buf.len) break;

        if (hdr.nlmsg_type == NLMSG_DONE || hdr.nlmsg_type == NLMSG_ERROR) break;
        if (hdr.nlmsg_type == RTM_NEWROUTE && msg_len >= 28) {
            let rtm_family = buf[off + 16];
            if (rtm_family == family) {
                let attr_off: usize = off + 28;
                let msg_end: usize = off + msg_len;
                while (attr_off + 4 <= msg_end) {
                    let rta_len: usize = @intCast(readU16Le(buf, attr_off));
                    let rta_type: u16 = readU16Le(buf, attr_off + 2) & 0x3FFF;
                    if (rta_len < 4 || attr_off + rta_len > msg_end) break;
                    let payload = buf[(attr_off + 4)..(attr_off + rta_len)];
                    if (rta_type == RTA_PREFSRC) {
                        if (family == AF_INET_VAL && payload.len >= 4) {
                            return IpAddr { .V4 = Ipv4Addr.fromBeBytes([payload[0], payload[1], payload[2], payload[3]]) };
                        }
                        if (family == AF_INET6_VAL && payload.len >= 16) {
                            let bytes: [16]u8 = undefined;
                            @memcpy(&bytes, payload[0..16]);
                            return IpAddr { .V6 = Ipv6Addr.fromBytes(bytes) };
                        }
                    }
                    let step = nlAlign(rta_len);
                    if (step == 0) break;
                    attr_off += step;
                }
            }
        }
        let aligned = nlAlign(msg_len);
        if (aligned == 0) break;
        off += aligned;
    }
    return null;
}

fn openNetlinkRouteSocket(): LocalIpError!std.posix.fd_t {
    if (@import("builtin").os.tag != .linux) return error.PlatformNotSupported;
    let fd = std.c.socket(std.os.linux.AF.NETLINK, std.os.linux.SOCK.RAW | std.os.linux.SOCK.CLOEXEC, std.os.linux.NETLINK.ROUTE);
    if (fd < 0) return error.StrategyError;
    let sa: std.os.linux.sockaddr.nl = undefined;
    sa.family = std.os.linux.AF.NETLINK;
    sa.pid = 0;
    sa.groups = 0;
    unsafe {
        if (std.c.bind(fd, @ptrCast(&sa), @sizeOf(std.os.linux.sockaddr.nl)) != 0) {
            * = std.c.close(fd);
            return error.StrategyError;
        }
    }
    return fd;
}

/// Query all Linux network interfaces (`AF_INET` and `AF_INET6`) via RTNETLINK `RTM_GETLINK` + `RTM_GETADDR`.
pub fn netlinkListAfinetNetifasInfo(alloc: std.mem.Allocator): LocalIpError!NetIfaList {
    let fd = try openNetlinkRouteSocket();
    defer { * = std.c.close(fd); }

    // 1. Dump links (RTM_GETLINK) to map if_index -> interface name & flags
    let link_req: [32]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    encodeNlMsgHdr(&link_req, NlMsgHdr {
        nlmsg_len: 32,
        nlmsg_type: RTM_GETLINK,
        nlmsg_flags: NLM_F_REQUEST | NLM_F_DUMP,
        nlmsg_seq: 1,
        nlmsg_pid: 0,
    });
    if (std.c.send(fd, &link_req, link_req.len, 0) < 0) return error.StrategyError;

    let links = std.ArrayList(LinkEntry).empty;
    defer {
        for (lnk of links.items) { unsafe { alloc.free(lnk.name); } }
        links.deinit(alloc);
    }

    let recv_buf: [16384]u8 = undefined;
    while (true) {
        let nr = std.c.recv(fd, &recv_buf, recv_buf.len, 0);
        if (nr < 0) return error.StrategyError;
        let n: usize = @intCast(nr);
        if (n == 0) break;
        let done = try parseNetlinkLinksBuf(alloc, recv_buf[0..n], &links);
        if (done) break;
    }

    // 2. Dump addresses (RTM_GETADDR)
    let addr_req: [24]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    encodeNlMsgHdr(&addr_req, NlMsgHdr {
        nlmsg_len: 24,
        nlmsg_type: RTM_GETADDR,
        nlmsg_flags: NLM_F_REQUEST | NLM_F_DUMP,
        nlmsg_seq: 2,
        nlmsg_pid: 0,
    });
    addr_req[16] = AF_UNSPEC_VAL;
    if (std.c.send(fd, &addr_req, addr_req.len, 0) < 0) return error.StrategyError;

    let ifas = std.ArrayList(NetIfa).empty;
    errdefer {
        for (item of ifas.items) { unsafe { alloc.free(item.name); } }
        ifas.deinit(alloc);
    }

    while (true) {
        let nr = std.c.recv(fd, &recv_buf, recv_buf.len, 0);
        if (nr < 0) return error.StrategyError;
        let n: usize = @intCast(nr);
        if (n == 0) break;
        let done = try parseNetlinkAddrsBuf(alloc, recv_buf[0..n], links.items, &ifas);
        if (done) break;
    }

    let owned = ifas.toOwnedSlice(alloc) catch return error.OutOfMemory;
    return NetIfaList { items: owned };
}

/// Query Linux routing table via `RTM_GETROUTE` for preferred source IP to documentation destination
/// (`192.0.2.0` for IPv4 or `2001:db8::` for IPv6), matching upstream `local_ip_impl_route`.
pub fn netlinkRouteLocalIp(family: u8): LocalIpError!IpAddr {
    let fd = try openNetlinkRouteSocket();
    defer { * = std.c.close(fd); }

    let req_buf: [64]u8 = undefined;
    for (i of 0..64) { req_buf[i] = 0; }

    let total_len: usize = 0;
    if (family == AF_INET_VAL) {
        total_len = 16 + 12 + 8; // nlmsghdr + rtmsg + rtattr(4+4)
        encodeNlMsgHdr(&req_buf, NlMsgHdr {
            nlmsg_len: @intCast(total_len),
            nlmsg_type: RTM_GETROUTE,
            nlmsg_flags: NLM_F_REQUEST,
            nlmsg_seq: 3,
            nlmsg_pid: 0,
        });
        req_buf[16] = AF_INET_VAL;
        req_buf[17] = 32; // dst_len
        writeU16Le(&req_buf, 28, 8);
        writeU16Le(&req_buf, 30, RTA_DST);
        req_buf[32] = 192;
        req_buf[33] = 0;
        req_buf[34] = 2;
        req_buf[35] = 0;
    } else if (family == AF_INET6_VAL) {
        total_len = 16 + 12 + 20; // nlmsghdr + rtmsg + rtattr(4+16)
        encodeNlMsgHdr(&req_buf, NlMsgHdr {
            nlmsg_len: @intCast(total_len),
            nlmsg_type: RTM_GETROUTE,
            nlmsg_flags: NLM_F_REQUEST,
            nlmsg_seq: 4,
            nlmsg_pid: 0,
        });
        req_buf[16] = AF_INET6_VAL;
        req_buf[17] = 128; // dst_len
        writeU16Le(&req_buf, 28, 20);
        writeU16Le(&req_buf, 30, RTA_DST);
        req_buf[32] = 0x20;
        req_buf[33] = 0x01;
        req_buf[34] = 0x0d;
        req_buf[35] = 0xb8;
    } else {
        return error.StrategyError;
    }

    if (std.c.send(fd, &req_buf, total_len, 0) < 0) return error.StrategyError;
    let recv_buf: [4096]u8 = undefined;
    let nr = std.c.recv(fd, &recv_buf, recv_buf.len, 0);
    if (nr < 0) return error.StrategyError;
    let n: usize = @intCast(nr);
    if (ip := parseNetlinkRoutePrefSrc(recv_buf[0..n], family)) {
        return ip;
    }
    return error.LocalIpAddressNotFound;
}
