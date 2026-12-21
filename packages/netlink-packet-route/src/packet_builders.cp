// High-level RTNetlink packet builders & NetlinkMessage(RouteNetlinkMessage) helpers.
const std = @import("std");
import {
    NLM_F_REQUEST,
    NLM_F_DUMP,
    NLM_F_ACK,
    NLM_F_CREATE,
    NLM_F_EXCL,
    NLM_F_REPLACE,
    NetlinkHeader,
    NetlinkMessage,
} from "netlink-packet-core";
import {
    AddressFamily,
    RawRouteNla,
    RouteDecodeErr,
    RouteIpAddr,
    RouteWireBuf,
} from "./common.cp";
import { AddressAttribute, AddressMessage, AddressScope, IFA_ADDRESS, IFA_LOCAL, IFA_LABEL } from "./address.cp";
import { LinkMessage, RouteMessage, RouteNetlinkMessage, TcMessage, TcHandle } from "./message.cp";
import { NeighbourMessage, NsidMessage, RuleMessage, StatsMessage } from "./sub_messages.cp";

pub const RouteNetlinkPacket = NetlinkMessage(RouteNetlinkMessage);

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETLINK` dump.
pub fn buildGetLinksPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket {
    let lm = LinkMessage.init();
    lm.header.interface_family = family;
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_link = lm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETADDR` dump.
pub fn buildGetAddressesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket {
    let am = AddressMessage.init();
    am.header.family = family;
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_address = am } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_NEWADDR` with an IPv4 address & label.
pub fn buildNewIpv4AddressPacket(
    allocator: std.mem.Allocator,
    ifindex: u32,
    ip: [4]u8,
    prefix_len: u8,
    label: []const u8,
    seq: u32,
): RouteNetlinkPacket! {
    let am = AddressMessage.init();
    errdefer am.deinit(allocator);
    am.header.family = .inet;
    am.header.prefix_len = prefix_len;
    am.header.scope = .universe;
    am.header.index = ifindex;
    try am.attributes.append(allocator, .{ .address = .{ .v4 = ip } });
    try am.attributes.append(allocator, .{ .local = .{ .v4 = ip } });
    if (label.len > 0) {
        try am.attributes.append(allocator, .{ .label = try unsafe { allocator.dupe(u8, label) } });
    }
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .new_address = am } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_ACK | NLM_F_CREATE | NLM_F_REPLACE;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETROUTE` dump.
pub fn buildGetRoutesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket {
    let rm = RouteMessage.init();
    rm.header.address_family = family;
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_route = rm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETNEIGH` dump.
pub fn buildGetNeighboursPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket {
    let nm = NeighbourMessage{ .header = .{ .family = family }, .attributes = .empty };
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_neighbour = nm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETRULE` dump.
pub fn buildGetRulesPacket(family: AddressFamily, seq: u32): RouteNetlinkPacket {
    let rm = RuleMessage{ .header = .{ .family = family }, .attributes = .empty };
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_rule = rm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETQDISC` dump.
pub fn buildGetQdiscsPacket(ifindex: i32, seq: u32): RouteNetlinkPacket {
    let tm = TcMessage{ .header = .{ .index = ifindex }, .attributes = .empty };
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_qdisc = tm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}

/// Build a `NetlinkMessage(RouteNetlinkMessage)` for `RTM_GETSTATS`.
pub fn buildGetStatsPacket(ifindex: u32, filter_mask: u32, seq: u32): RouteNetlinkPacket {
    let sm = StatsMessage{ .header = .{ .ifindex = ifindex, .filter_mask = filter_mask }, .attributes = .empty };
    let pkt = RouteNetlinkPacket.fromPayload(.{ .inner = .{ .get_stats = sm } });
    pkt.header.flags = NLM_F_REQUEST | NLM_F_DUMP;
    pkt.header.sequence_number = seq;
    pkt.finalize();
    return pkt;
}
