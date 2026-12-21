// Linux Netlink (`NETLINK_ROUTE`) `RTM_GETLINK` and `RTM_GETADDR` wire protocol and socket engine.
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/netlink.rs.

import {
    Ipv4Addr,
    Ipv6Addr,
} from "../../../lib/net/address.cp";
import {
    IfOperStatus,
    MacAddr,
    IpAddr,
    IFF_BROADCAST,
    IFF_POINTOPOINT,
    IFF_RUNNING,
} from "./types.cp";

const std = @import("std");

/// Netlink message header & protocol constants.
pub const NLMSG_HDR_LEN: usize = 16;
pub const NLMSG_NOOP: u16 = 1;
pub const NLMSG_ERROR: u16 = 2;
pub const NLMSG_DONE: u16 = 3;
pub const NLMSG_OVERRUN: u16 = 4;

pub const NLM_F_REQUEST: u16 = 0x0001;
pub const NLM_F_MULTI: u16 = 0x0002;
pub const NLM_F_ACK: u16 = 0x0004;
pub const NLM_F_DUMP_INTR: u16 = 0x0010;
pub const NLM_F_ROOT: u16 = 0x0100;
pub const NLM_F_MATCH: u16 = 0x0200;
pub const NLM_F_DUMP: u16 = NLM_F_ROOT | NLM_F_MATCH;

/// RTNetlink message types.
pub const RTM_NEWLINK: u16 = 16;
pub const RTM_DELLINK: u16 = 17;
pub const RTM_GETLINK: u16 = 18;
pub const RTM_NEWADDR: u16 = 20;
pub const RTM_DELADDR: u16 = 21;
pub const RTM_GETADDR: u16 = 22;

/// Struct payload lengths.
pub const IFINFOMSG_LEN: usize = 16;
pub const IFADDRMSG_LEN: usize = 8;
pub const RTA_HDR_LEN: usize = 4;

/// Link attribute types (`IFLA_*`).
pub const IFLA_ADDRESS: u16 = 1;
pub const IFLA_BROADCAST: u16 = 2;
pub const IFLA_IFNAME: u16 = 3;
pub const IFLA_MTU: u16 = 4;
pub const IFLA_OPERSTATE: u16 = 16;

/// Address attribute types (`IFA_*`).
pub const IFA_ADDRESS: u16 = 1;
pub const IFA_LOCAL: u16 = 2;
pub const IFA_LABEL: u16 = 3;
pub const IFA_BROADCAST: u16 = 4;
pub const IFA_FLAGS: u16 = 8;

/// Multicast group masks for link & address change notifications.
pub const RTNLGRP_LINK: u32 = 1;
pub const RTNLGRP_IPV4_IFADDR: u32 = 1 << 4;
pub const RTNLGRP_IPV6_IFADDR: u32 = 1 << 8;

pub const MAX_DUMP_ATTEMPTS: usize = 3;
pub const RECV_BUFFER_LEN: usize = 65536;

/// Align `len` up to the 4-byte Netlink boundary (`NLMSG_ALIGN` / `RTA_ALIGN`).
pub fn nlAlign4(len: usize): usize {
    return (len + 3) & ~@as(usize, 3);
}

/// Parsed 16-byte `nlmsghdr`.
pub struct NlMsgHdr {
    pub nlmsg_len: u32,
    pub nlmsg_type: u16,
    pub nlmsg_flags: u16,
    pub nlmsg_seq: u32,
    pub nlmsg_pid: u32,

    pub static fn decode(buf: []const u8): NlMsgHdr? {
        if (buf.len < NLMSG_HDR_LEN) return null;
        return NlMsgHdr {
            nlmsg_len: std.mem.readInt(u32, buf[0..4], .little),
            nlmsg_type: std.mem.readInt(u16, buf[4..6], .little),
            nlmsg_flags: std.mem.readInt(u16, buf[6..8], .little),
            nlmsg_seq: std.mem.readInt(u32, buf[8..12], .little),
            nlmsg_pid: std.mem.readInt(u32, buf[12..16], .little),
        };
    }

    pub fn encode(out: *[16]u8) {
        std.mem.writeInt(u32, out.*[0..4], _.nlmsg_len, .little);
        std.mem.writeInt(u16, out.*[4..6], _.nlmsg_type, .little);
        std.mem.writeInt(u16, out.*[6..8], _.nlmsg_flags, .little);
        std.mem.writeInt(u32, out.*[8..12], _.nlmsg_seq, .little);
        std.mem.writeInt(u32, out.*[12..16], _.nlmsg_pid, .little);
    }

    pub fn isDumpInterrupted(): bool {
        return (_.nlmsg_flags & NLM_F_DUMP_INTR) != 0;
    }
}

/// A single RTNetlink attribute (`struct rtattr`).
pub struct RtAttr {
    pub rta_type: u16,
    pub data: []const u8,
}

/// Zero-copy iterator over aligned `rtattr` records inside a Netlink message payload.
pub struct RtAttrIter {
    pub buf: []const u8,
    pub pos: usize,

    pub static fn init(buf: []const u8): RtAttrIter {
        return RtAttrIter { buf: buf, pos: 0 };
    }

    pub fn next(*_): RtAttr? {
        if (_.pos + RTA_HDR_LEN > _.buf.len) return null;
        const rta_len: usize = std.mem.readInt(u16, _.buf[_.pos..(_.pos + 2)][0..2], .little);
        const rta_type: u16 = std.mem.readInt(u16, _.buf[(_.pos + 2)..(_.pos + 4)][0..2], .little) & 0x7FFF;
        if (rta_len < RTA_HDR_LEN || _.pos + rta_len > _.buf.len) {
            _.pos = _.buf.len;
            return null;
        }
        const data = _.buf[(_.pos + RTA_HDR_LEN)..(_.pos + rta_len)];
        const step = nlAlign4(rta_len);
        if (_.pos + step > _.buf.len) {
            _.pos = _.buf.len;
        } else {
            _.pos += step;
        }
        return RtAttr { rta_type: rta_type, data: data };
    }
}

/// A single Netlink message slice yielded by `NlMsgIter`.
pub struct NlMsg {
    pub hdr: NlMsgHdr,
    pub payload: []const u8,
}

/// Zero-copy iterator over concatenated `nlmsghdr` messages inside a recv buffer.
pub struct NlMsgIter {
    pub buf: []const u8,
    pub pos: usize,

    pub static fn init(buf: []const u8): NlMsgIter {
        return NlMsgIter { buf: buf, pos: 0 };
    }

    pub fn next(*_): NlMsg? {
        if (_.pos + NLMSG_HDR_LEN > _.buf.len) return null;
        const hdr = NlMsgHdr.decode(_.buf[_.pos..]);
        if (hdr == null) {
            _.pos = _.buf.len;
            return null;
        }
        const h = hdr.?;
        const msg_len: usize = @intCast(h.nlmsg_len);
        if (msg_len < NLMSG_HDR_LEN || _.pos + msg_len > _.buf.len) {
            _.pos = _.buf.len;
            return null;
        }
        const payload = _.buf[(_.pos + NLMSG_HDR_LEN)..(_.pos + msg_len)];
        const step = nlAlign4(msg_len);
        if (_.pos + step > _.buf.len) {
            _.pos = _.buf.len;
        } else {
            _.pos += step;
        }
        return NlMsg { hdr: h, payload: payload };
    }
}

/// Parsed link entry from an `RTM_NEWLINK` message.
pub struct NetlinkLink {
    pub index: u32,
    pub flags: u32,
    pub name: []u8,
    pub mac_addr: MacAddr?,
    pub oper_status: IfOperStatus,
    pub mtu: u32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = _.name[0..0];
        }
    }
}

/// Parsed address entry from an `RTM_NEWADDR` message.
pub struct NetlinkAddr {
    pub family: u8,
    pub prefixlen: u8,
    pub flags: u32,
    pub scope: u8,
    pub index: u32,
    pub local: IpAddr?,
    pub address: IpAddr?,
    pub broadcast: IpAddr?,
    pub label: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.label != null) {
            unsafe { alloc.free(_.label.?); }
            _.label = null;
        }
    }

    /// Return the primary interface IP (`IFA_LOCAL` preferred over `IFA_ADDRESS`, matching glibc/bionic).
    pub fn primaryIp(): IpAddr? {
        if (_.local != null) return _.local;
        return _.address;
    }
}

/// Extract a nul-trimmed interface name slice from an `IFLA_IFNAME` / `IFA_LABEL` attribute.
pub fn trimNulSlice(data: []const u8): []const u8 {
    let n: usize = 0;
    while (n < data.len && data[n] != 0) {
        n += 1;
    }
    return data[0..n];
}

/// Parse an `RTM_NEWLINK` payload into a `NetlinkLink`.
pub fn parseLinkPayload(alloc: std.mem.Allocator, payload: []const u8): !NetlinkLink? {
    if (payload.len < IFINFOMSG_LEN) return null;
    const index: u32 = std.mem.readInt(u32, payload[4..8], .little);
    const flags: u32 = std.mem.readInt(u32, payload[8..12], .little);

    let name_slice: []const u8 = "";
    let mac: MacAddr? = null;
    let oper: IfOperStatus = if ((flags & IFF_RUNNING) != 0) IfOperStatus.Up else IfOperStatus.Unknown;
    let mtu: u32 = 0;

    let it = RtAttrIter.init(payload[IFINFOMSG_LEN..]);
    while (attr := it.next()) {
        if (attr.rta_type == IFLA_IFNAME) {
            name_slice = trimNulSlice(attr.data);
        } else if (attr.rta_type == IFLA_ADDRESS && attr.data.len == 6) {
            mac = MacAddr.init(
                attr.data[0],
                attr.data[1],
                attr.data[2],
                attr.data[3],
                attr.data[4],
                attr.data[5],
            );
        } else if (attr.rta_type == IFLA_OPERSTATE && attr.data.len >= 1) {
            const parsed_oper = IfOperStatus.fromLinuxOperState(attr.data[0]);
            // Note: loopback interfaces report IF_OPER_UNKNOWN(0) even while IFF_RUNNING is set
            if (parsed_oper != IfOperStatus.Unknown) {
                oper = parsed_oper;
            }
        } else if (attr.rta_type == IFLA_MTU && attr.data.len >= 4) {
            mtu = std.mem.readInt(u32, attr.data[0..4], .little);
        }
    }

    if (name_slice.len == 0) return null;
    const owned_name = try unsafe { alloc.dupe(u8, name_slice) };
    return NetlinkLink {
        index: index,
        flags: flags,
        name: owned_name,
        mac_addr: mac,
        oper_status: oper,
        mtu: mtu,
    };
}

/// Decode an IPv4 or IPv6 attribute payload according to `ifa_family`.
pub fn decodeAttrIp(family: u8, data: []const u8): IpAddr? {
    if (family == @as(u8, @intCast(std.c.AF.INET)) && data.len == 4) {
        return IpAddr.fromV4(Ipv4Addr.init(data[0], data[1], data[2], data[3]));
    }
    if (family == @as(u8, @intCast(std.c.AF.INET6)) && data.len == 16) {
        let b: [16]u8 = undefined;
        @memcpy(b[0..16], data[0..16]);
        return IpAddr.fromV6Bytes(b);
    }
    return null;
}

/// Parse an `RTM_NEWADDR` payload into a `NetlinkAddr`.
pub fn parseAddrPayload(alloc: std.mem.Allocator, payload: []const u8): !NetlinkAddr? {
    if (payload.len < IFADDRMSG_LEN) return null;
    const family: u8 = payload[0];
    const prefixlen: u8 = payload[1];
    let flags: u32 = @as(u32, payload[2]);
    const scope: u8 = payload[3];
    const index: u32 = std.mem.readInt(u32, payload[4..8], .little);

    if (family != @as(u8, @intCast(std.c.AF.INET)) && family != @as(u8, @intCast(std.c.AF.INET6))) {
        return null;
    }

    let local_ip: IpAddr? = null;
    let addr_ip: IpAddr? = null;
    let bcast_ip: IpAddr? = null;
    let label_owned: ([]u8)? = null;
    errdefer {
        if (label_owned != null) unsafe { alloc.free(label_owned.?); }
    }

    let it = RtAttrIter.init(payload[IFADDRMSG_LEN..]);
    while (attr := it.next()) {
        if (attr.rta_type == IFA_LOCAL) {
            local_ip = decodeAttrIp(family, attr.data);
        } else if (attr.rta_type == IFA_ADDRESS) {
            addr_ip = decodeAttrIp(family, attr.data);
        } else if (attr.rta_type == IFA_BROADCAST) {
            bcast_ip = decodeAttrIp(family, attr.data);
        } else if (attr.rta_type == IFA_LABEL) {
            const trimmed = trimNulSlice(attr.data);
            if (trimmed.len > 0) {
                if (label_owned != null) unsafe { alloc.free(label_owned.?); }
                label_owned = try unsafe { alloc.dupe(u8, trimmed) };
            }
        } else if (attr.rta_type == IFA_FLAGS && attr.data.len >= 4) {
            flags = std.mem.readInt(u32, attr.data[0..4], .little);
        }
    }

    if (local_ip == null && addr_ip == null) {
        if (label_owned != null) unsafe { alloc.free(label_owned.?); }
        return null;
    }

    return NetlinkAddr {
        family: family,
        prefixlen: prefixlen,
        flags: flags,
        scope: scope,
        index: index,
        local: local_ip,
        address: addr_ip,
        broadcast: bcast_ip,
        label: label_owned,
    };
}

/// Build an `RTM_GETLINK` or `RTM_GETADDR` Netlink dump request packet.
pub fn buildDumpRequest(msg_type: u16, seq: u32, payload_len: usize, out: []u8): usize {
    const total = NLMSG_HDR_LEN + payload_len;
    let i: usize = 0;
    while (i < total && i < out.len) {
        out[i] = 0;
        i += 1;
    }
    const hdr = NlMsgHdr {
        nlmsg_len: @intCast(total),
        nlmsg_type: msg_type,
        nlmsg_flags: NLM_F_REQUEST | NLM_F_DUMP,
        nlmsg_seq: seq,
        nlmsg_pid: 0,
    };
    let hdr_bytes: [16]u8 = undefined;
    hdr.encode(&hdr_bytes);
    @memcpy(out[0..16], hdr_bytes[0..16]);
    return total;
}

/// Result of a Netlink dump (`consistent == false` means `NLM_F_DUMP_INTR` was set and caller should retry).
pub struct DumpOutcome {
    pub consistent: bool,
}

/// Owning wrapper around a Linux `AF_NETLINK` / `NETLINK_ROUTE` socket.
pub struct NetlinkSocket {
    pub fd: i32,
    pub next_seq: u32,

    pub static fn open(groups: u32): !NetlinkSocket {
        const sock_type: u32 = @as(u32, std.os.linux.SOCK.RAW) | @as(u32, std.os.linux.SOCK.CLOEXEC);
        const rc = std.os.linux.socket(std.os.linux.AF.NETLINK, sock_type, std.os.linux.NETLINK.ROUTE);
        if (std.os.linux.errno(rc) != .SUCCESS) return error.NetlinkSocketFailed;
        const fd: i32 = @intCast(rc);

        let sa: std.os.linux.sockaddr.nl = std.mem.zeroes(std.os.linux.sockaddr.nl);
        sa.family = std.os.linux.AF.NETLINK;
        sa.pid = 0;
        sa.groups = groups;
        const bind_rc = std.os.linux.bind(fd, unsafe { @ptrCast(&sa) }, @sizeOf(std.os.linux.sockaddr.nl));
        if (std.os.linux.errno(bind_rc) != .SUCCESS) {
            * = std.os.linux.close(fd);
            return error.NetlinkBindFailed;
        }
        return NetlinkSocket { fd: fd, next_seq: 1 };
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = std.os.linux.close(_.fd);
            _.fd = -1;
        }
    }

    /// Dump all links (`RTM_GETLINK`) into `out_links`.
    pub fn dumpLinks(*_, alloc: std.mem.Allocator, out_links: *std.ArrayList(NetlinkLink)): !DumpOutcome {
        const seq = _.next_seq;
        _.next_seq += 1;

        let req: [NLMSG_HDR_LEN + IFINFOMSG_LEN]u8 = undefined;
        const req_len = buildDumpRequest(RTM_GETLINK, seq, IFINFOMSG_LEN, req[0..]);
        const sent = std.os.linux.sendto(_.fd, req[0..].ptr, req_len, 0, null, 0);
        if (std.os.linux.errno(sent) != .SUCCESS) return error.NetlinkSendFailed;

        const recv_buf = try unsafe { alloc.alloc(u8, RECV_BUFFER_LEN) };
        defer { unsafe { alloc.free(recv_buf); } }

        let consistent = true;
        while (true) {
            const n_rc = std.os.linux.recvfrom(_.fd, recv_buf.ptr, recv_buf.len, 0, null, null);
            const err = std.os.linux.errno(n_rc);
            if (err == .INTR) continue;
            if (err != .SUCCESS) return error.NetlinkRecvFailed;
            const n: usize = @intCast(n_rc);
            if (n == 0) break;

            let it = NlMsgIter.init(recv_buf[0..n]);
            let done = false;
            while (msg := it.next()) {
                if (msg.hdr.nlmsg_seq != seq) continue;
                if (msg.hdr.isDumpInterrupted()) consistent = false;
                if (msg.hdr.nlmsg_type == NLMSG_DONE) {
                    done = true;
                    break;
                }
                if (msg.hdr.nlmsg_type == NLMSG_ERROR) {
                    if (msg.payload.len >= 4) {
                        const nl_err = std.mem.readInt(i32, msg.payload[0..4], .little);
                        if (nl_err != 0) return error.NetlinkErrorResponse;
                    }
                    done = true;
                    break;
                }
                if (msg.hdr.nlmsg_type == RTM_NEWLINK) {
                    if (link := try parseLinkPayload(alloc, msg.payload)) {
                        try out_links.append(alloc, link);
                    }
                }
            }
            if (done) break;
        }
        return DumpOutcome { consistent: consistent };
    }

    /// Dump all addresses (`RTM_GETADDR`) into `out_addrs`.
    pub fn dumpAddrs(*_, alloc: std.mem.Allocator, out_addrs: *std.ArrayList(NetlinkAddr)): !DumpOutcome {
        const seq = _.next_seq;
        _.next_seq += 1;

        let req: [NLMSG_HDR_LEN + IFADDRMSG_LEN]u8 = undefined;
        const req_len = buildDumpRequest(RTM_GETADDR, seq, IFADDRMSG_LEN, req[0..]);
        const sent = std.os.linux.sendto(_.fd, req[0..].ptr, req_len, 0, null, 0);
        if (std.os.linux.errno(sent) != .SUCCESS) return error.NetlinkSendFailed;

        const recv_buf = try unsafe { alloc.alloc(u8, RECV_BUFFER_LEN) };
        defer { unsafe { alloc.free(recv_buf); } }

        let consistent = true;
        while (true) {
            const n_rc = std.os.linux.recvfrom(_.fd, recv_buf.ptr, recv_buf.len, 0, null, null);
            const err = std.os.linux.errno(n_rc);
            if (err == .INTR) continue;
            if (err != .SUCCESS) return error.NetlinkRecvFailed;
            const n: usize = @intCast(n_rc);
            if (n == 0) break;

            let it = NlMsgIter.init(recv_buf[0..n]);
            let done = false;
            while (msg := it.next()) {
                if (msg.hdr.nlmsg_seq != seq) continue;
                if (msg.hdr.isDumpInterrupted()) consistent = false;
                if (msg.hdr.nlmsg_type == NLMSG_DONE) {
                    done = true;
                    break;
                }
                if (msg.hdr.nlmsg_type == NLMSG_ERROR) {
                    if (msg.payload.len >= 4) {
                        const nl_err = std.mem.readInt(i32, msg.payload[0..4], .little);
                        if (nl_err != 0) return error.NetlinkErrorResponse;
                    }
                    done = true;
                    break;
                }
                if (msg.hdr.nlmsg_type == RTM_NEWADDR) {
                    if (addr := try parseAddrPayload(alloc, msg.payload)) {
                        try out_addrs.append(alloc, addr);
                    }
                }
            }
            if (done) break;
        }
        return DumpOutcome { consistent: consistent };
    }
}
