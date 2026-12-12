// High-level RTNetlink message builders, LinkStats64, AddrCacheInfo, FibRule, and Nexthop codecs.
const std = @import("std");
import {
    Arphrd,
    Ifa,
    IfaF,
    Iff,
    Ifla,
    Nda,
    Nud,
    RtAddrFamily,
    RtScope,
    RtTable,
    Rta,
    Rtm,
    Rtn,
    Rtprot,
    Tca,
} from "./consts_rtnl.cp";
import { NlmF } from "./consts_nl.cp";
import { AttrList, Nlattr } from "./attr.cp";
import { NlPayload, Nlmsghdr } from "./nl.cp";
import { Ifaddrmsg, Ifinfomsg, Ndmsg, Rtmsg, Tcmsg } from "./rtnl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// 64-bit interface traffic statistics (`struct rtnl_link_stats64`, 23 * 8 = 184 bytes).
pub struct RtnlLinkStats64 {
    rx_packets: u64 = 0;
    tx_packets: u64 = 0;
    rx_bytes: u64 = 0;
    tx_bytes: u64 = 0;
    rx_errors: u64 = 0;
    tx_errors: u64 = 0;
    rx_dropped: u64 = 0;
    tx_dropped: u64 = 0;
    multicast: u64 = 0;
    collisions: u64 = 0;
    rx_length_errors: u64 = 0;
    rx_over_errors: u64 = 0;
    rx_crc_errors: u64 = 0;
    rx_frame_errors: u64 = 0;
    rx_fifo_errors: u64 = 0;
    rx_missed_errors: u64 = 0;
    tx_aborted_errors: u64 = 0;
    tx_carrier_errors: u64 = 0;
    tx_fifo_errors: u64 = 0;
    tx_heartbeat_errors: u64 = 0;
    tx_window_errors: u64 = 0;
    rx_compressed: u64 = 0;
    tx_compressed: u64 = 0;

    pub const WIRE_SIZE: usize = 23 * 8;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU64Le(_.rx_packets);
        try dst.appendU64Le(_.tx_packets);
        try dst.appendU64Le(_.rx_bytes);
        try dst.appendU64Le(_.tx_bytes);
        try dst.appendU64Le(_.rx_errors);
        try dst.appendU64Le(_.tx_errors);
        try dst.appendU64Le(_.rx_dropped);
        try dst.appendU64Le(_.tx_dropped);
        try dst.appendU64Le(_.multicast);
        try dst.appendU64Le(_.collisions);
        try dst.appendU64Le(_.rx_length_errors);
        try dst.appendU64Le(_.rx_over_errors);
        try dst.appendU64Le(_.rx_crc_errors);
        try dst.appendU64Le(_.rx_frame_errors);
        try dst.appendU64Le(_.rx_fifo_errors);
        try dst.appendU64Le(_.rx_missed_errors);
        try dst.appendU64Le(_.tx_aborted_errors);
        try dst.appendU64Le(_.tx_carrier_errors);
        try dst.appendU64Le(_.tx_fifo_errors);
        try dst.appendU64Le(_.tx_heartbeat_errors);
        try dst.appendU64Le(_.tx_window_errors);
        try dst.appendU64Le(_.rx_compressed);
        try dst.appendU64Le(_.tx_compressed);
    }

    pub static fn deserialize(bytes: []const u8): RtnlLinkStats64! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        return .{
            .rx_packets = try r.readU64Le(),
            .tx_packets = try r.readU64Le(),
            .rx_bytes = try r.readU64Le(),
            .tx_bytes = try r.readU64Le(),
            .rx_errors = try r.readU64Le(),
            .tx_errors = try r.readU64Le(),
            .rx_dropped = try r.readU64Le(),
            .tx_dropped = try r.readU64Le(),
            .multicast = try r.readU64Le(),
            .collisions = try r.readU64Le(),
            .rx_length_errors = try r.readU64Le(),
            .rx_over_errors = try r.readU64Le(),
            .rx_crc_errors = try r.readU64Le(),
            .rx_frame_errors = try r.readU64Le(),
            .rx_fifo_errors = try r.readU64Le(),
            .rx_missed_errors = try r.readU64Le(),
            .tx_aborted_errors = try r.readU64Le(),
            .tx_carrier_errors = try r.readU64Le(),
            .tx_fifo_errors = try r.readU64Le(),
            .tx_heartbeat_errors = try r.readU64Le(),
            .tx_window_errors = try r.readU64Le(),
            .rx_compressed = try r.readU64Le(),
            .tx_compressed = try r.readU64Le(),
        };
    }

    pub fn totalErrors(): u64 {
        return _.rx_errors + _.tx_errors;
    }

    pub fn totalDropped(): u64 {
        return _.rx_dropped + _.tx_dropped;
    }
}

/// Interface address lifetime cache info (`struct ifa_cacheinfo`, 16 bytes).
pub struct IfaCacheInfo {
    ifa_prefered: u32 = 0xFFFF_FFFF;
    ifa_valid: u32 = 0xFFFF_FFFF;
    cstamp: u32 = 0;
    tstamp: u32 = 0;

    pub const WIRE_SIZE: usize = 16;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU32Le(_.ifa_prefered);
        try dst.appendU32Le(_.ifa_valid);
        try dst.appendU32Le(_.cstamp);
        try dst.appendU32Le(_.tstamp);
    }

    pub static fn deserialize(bytes: []const u8): IfaCacheInfo! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        return .{
            .ifa_prefered = try r.readU32Le(),
            .ifa_valid = try r.readU32Le(),
            .cstamp = try r.readU32Le(),
            .tstamp = try r.readU32Le(),
        };
    }

    pub fn isPermanent(): bool {
        return _.ifa_prefered == 0xFFFF_FFFF && _.ifa_valid == 0xFFFF_FFFF;
    }
}

/// Neighbor cache info (`struct nda_cacheinfo`, 16 bytes).
pub struct NdaCacheInfo {
    ndm_confirmed: u32 = 0;
    ndm_used: u32 = 0;
    ndm_updated: u32 = 0;
    ndm_refcnt: u32 = 0;

    pub const WIRE_SIZE: usize = 16;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU32Le(_.ndm_confirmed);
        try dst.appendU32Le(_.ndm_used);
        try dst.appendU32Le(_.ndm_updated);
        try dst.appendU32Le(_.ndm_refcnt);
    }

    pub static fn deserialize(bytes: []const u8): NdaCacheInfo! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        return .{
            .ndm_confirmed = try r.readU32Le(),
            .ndm_used = try r.readU32Le(),
            .ndm_updated = try r.readU32Le(),
            .ndm_refcnt = try r.readU32Le(),
        };
    }
}

/// Multipath route nexthop header (`struct rtnexthop`, 8 bytes + nested RTAs).
pub struct RtNexthop {
    rtnh_len: u16 = 8;
    rtnh_flags: u8 = 0;
    rtnh_hops: u8 = 0;
    rtnh_ifindex: i32 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator, ifindex: i32, hops: u8, flags: u8): RtNexthop {
        return .{
            .rtnh_len = 8,
            .rtnh_flags = flags,
            .rtnh_hops = hops,
            .rtnh_ifindex = ifindex,
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        let attrs_buf = Buffer.init(dst.allocator);
        defer attrs_buf.deinit();
        try _.rtattrs.serializeAll(&attrs_buf);

        const total: u16 = @intCast(8 + attrs_buf.len());
        try dst.appendU16Le(total);
        try dst.appendByte(_.rtnh_flags);
        try dst.appendByte(_.rtnh_hops);
        try dst.appendI32Le(_.rtnh_ifindex);
        try dst.appendSlice(attrs_buf.asSlice());
    }

    pub static fn deserialize(allocator: std.mem.Allocator, reader: *ByteReader): RtNexthop! {
        if (reader.remaining() < 8) return NeliErr.UnexpectedEof;
        const len = try reader.readU16Le();
        const flags = try reader.readU8();
        const hops = try reader.readU8();
        const ifindex = try reader.readI32Le();
        if (len < 8) return NeliErr.InvalidLength;
        const attr_len: usize = @as(usize, len) - 8;
        const attr_bytes = try reader.readBytes(attr_len);
        const attrs = try AttrList.parseAll(allocator, attr_bytes);
        return .{
            .rtnh_len = len,
            .rtnh_flags = flags,
            .rtnh_hops = hops,
            .rtnh_ifindex = ifindex,
            .rtattrs = attrs,
        };
    }
}

/// High-level builder for constructing RTNetlink link messages (`RTM_NEWLINK` / `RTM_GETLINK` / `RTM_SETLINK`).
pub struct LinkRequestBuilder {
    allocator: std.mem.Allocator;
    msg: Ifinfomsg;

    pub static fn init(allocator: std.mem.Allocator): LinkRequestBuilder {
        return .{
            .allocator = allocator,
            .msg = Ifinfomsg.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.msg.deinit();
    }

    pub fn setIndex(*_, ifindex: i32): *LinkRequestBuilder {
        _.msg.ifi_index = ifindex;
        return _;
    }

    pub fn setUp(*_, up: bool): *LinkRequestBuilder {
        _.msg.ifi_change |= Iff.UP;
        if (up) {
            _.msg.ifi_flags |= Iff.UP;
        } else {
            _.msg.ifi_flags &= (~Iff.UP);
        }
        return _;
    }

    pub fn setName(*_, name: []const u8): void! {
        try _.msg.rtattrs.pushString(Ifla.IFNAME, name);
    }

    pub fn setMtu(*_, mtu: u32): void! {
        try _.msg.rtattrs.pushU32(Ifla.MTU, mtu);
    }

    pub fn setMacAddress(*_, mac: [6]u8): void! {
        try _.msg.rtattrs.pushBytes(Ifla.ADDRESS, &mac);
    }

    pub fn setMaster(*_, master_ifindex: u32): void! {
        try _.msg.rtattrs.pushU32(Ifla.MASTER, master_ifindex);
    }

    pub fn buildGetDump(seq: u32): Nlmsghdr! {
        const body = try _.msg.toBytes(_.allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
        return Nlmsghdr.init(Rtm.GETLINK, flags, seq, 0, .{ .payload = body });
    }

    pub fn buildSetLink(seq: u32): Nlmsghdr! {
        const body = try _.msg.toBytes(_.allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK);
        return Nlmsghdr.init(Rtm.SETLINK, flags, seq, 0, .{ .payload = body });
    }
}

/// High-level builder for constructing RTNetlink route messages (`RTM_NEWROUTE` / `RTM_DELROUTE` / `RTM_GETROUTE`).
pub struct RouteRequestBuilder {
    allocator: std.mem.Allocator;
    msg: Rtmsg;

    pub static fn initV4(allocator: std.mem.Allocator): RouteRequestBuilder {
        let m = Rtmsg.init(allocator);
        m.rtm_family = RtAddrFamily.INET;
        m.rtm_table = RtTable.MAIN;
        m.rtm_protocol = Rtprot.STATIC;
        m.rtm_scope = RtScope.UNIVERSE;
        m.rtm_type = Rtn.UNICAST;
        return .{
            .allocator = allocator,
            .msg = m,
        };
    }

    pub static fn initV6(allocator: std.mem.Allocator): RouteRequestBuilder {
        let m = Rtmsg.init(allocator);
        m.rtm_family = RtAddrFamily.INET6;
        m.rtm_table = RtTable.MAIN;
        m.rtm_protocol = Rtprot.STATIC;
        m.rtm_scope = RtScope.UNIVERSE;
        m.rtm_type = Rtn.UNICAST;
        return .{
            .allocator = allocator,
            .msg = m,
        };
    }

    pub fn deinit(*_) {
        _.msg.deinit();
    }

    pub fn setDstV4(*_, ip: [4]u8, prefix_len: u8): void! {
        _.msg.rtm_dst_len = prefix_len;
        try _.msg.rtattrs.pushBytes(Rta.DST, &ip);
    }

    pub fn setGatewayV4(*_, gw: [4]u8): void! {
        try _.msg.rtattrs.pushBytes(Rta.GATEWAY, &gw);
    }

    pub fn setOif(*_, ifindex: u32): void! {
        try _.msg.rtattrs.pushU32(Rta.OIF, ifindex);
    }

    pub fn setPriority(*_, metric: u32): void! {
        try _.msg.rtattrs.pushU32(Rta.PRIORITY, metric);
    }

    pub fn setTable(*_, table_id: u32): void! {
        if (table_id <= 255) {
            _.msg.rtm_table = @intCast(table_id);
        } else {
            _.msg.rtm_table = RtTable.UNSPEC;
            try _.msg.rtattrs.pushU32(Rta.TABLE, table_id);
        }
    }

    pub fn buildAddRoute(seq: u32): Nlmsghdr! {
        const body = try _.msg.toBytes(_.allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK | NlmF.CREATE | NlmF.EXCL);
        return Nlmsghdr.init(Rtm.NEWROUTE, flags, seq, 0, .{ .payload = body });
    }

    pub fn buildGetDump(seq: u32): Nlmsghdr! {
        const body = try _.msg.toBytes(_.allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
        return Nlmsghdr.init(Rtm.GETROUTE, flags, seq, 0, .{ .payload = body });
    }
}

/// High-level builder for constructing RTNetlink IPv4/IPv6 address messages (`RTM_NEWADDR` / `RTM_DELADDR`).
pub struct AddrRequestBuilder {
    allocator: std.mem.Allocator;
    msg: Ifaddrmsg;

    pub static fn initV4(allocator: std.mem.Allocator, ifindex: u32, ip: [4]u8, prefix_len: u8): AddrRequestBuilder! {
        let m = Ifaddrmsg.init(allocator);
        errdefer m.deinit();
        m.ifa_family = RtAddrFamily.INET;
        m.ifa_prefixlen = prefix_len;
        m.ifa_scope = RtScope.UNIVERSE;
        m.ifa_index = ifindex;
        try m.rtattrs.pushBytes(Ifa.LOCAL, &ip);
        try m.rtattrs.pushBytes(Ifa.ADDRESS, &ip);
        return .{
            .allocator = allocator,
            .msg = m,
        };
    }

    pub fn deinit(*_) {
        _.msg.deinit();
    }

    pub fn setLabel(*_, label: []const u8): void! {
        try _.msg.rtattrs.pushString(Ifa.LABEL, label);
    }

    pub fn setBroadcastV4(*_, bcast: [4]u8): void! {
        try _.msg.rtattrs.pushBytes(Ifa.BROADCAST, &bcast);
    }

    pub fn buildAdd(seq: u32): Nlmsghdr! {
        const body = try _.msg.toBytes(_.allocator);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.ACK | NlmF.CREATE | NlmF.REPLACE);
        return Nlmsghdr.init(Rtm.NEWADDR, flags, seq, 0, .{ .payload = body });
    }
}
