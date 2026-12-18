// RTNetlink RouteMessage, LinkMessage, TcMessage, TcActionMessage, and top-level RouteNetlinkMessage.
const std = @import("std");
import { NetlinkHeader, NlasIterator } from "netlink-packet-core";
import {
    AddressFamily,
    RTM_DELACTION,
    RTM_DELADDR,
    RTM_DELADDRLABEL,
    RTM_DELCHAIN,
    RTM_DELLINK,
    RTM_DELLINKPROP,
    RTM_DELNEIGH,
    RTM_DELNSID,
    RTM_DELQDISC,
    RTM_DELROUTE,
    RTM_DELRULE,
    RTM_DELTCLASS,
    RTM_DELTFILTER,
    RTM_GETACTION,
    RTM_GETADDR,
    RTM_GETADDRLABEL,
    RTM_GETCHAIN,
    RTM_GETLINK,
    RTM_GETNEIGH,
    RTM_GETNEIGHTBL,
    RTM_GETNSID,
    RTM_GETQDISC,
    RTM_GETROUTE,
    RTM_GETRULE,
    RTM_GETSTATS,
    RTM_GETTCLASS,
    RTM_GETTFILTER,
    RTM_NEWACTION,
    RTM_NEWADDR,
    RTM_NEWADDRLABEL,
    RTM_NEWCHAIN,
    RTM_NEWLINK,
    RTM_NEWLINKPROP,
    RTM_NEWNEIGH,
    RTM_NEWNEIGHTBL,
    RTM_NEWNSID,
    RTM_NEWPREFIX,
    RTM_NEWQDISC,
    RTM_NEWROUTE,
    RTM_NEWRULE,
    RTM_NEWSTATS,
    RTM_NEWTCLASS,
    RTM_NEWTFILTER,
    RTM_SETLINK,
    RTM_SETNEIGHTBL,
    RawRouteNla,
    RouteDecodeErr,
    RouteWireBuf,
    freeRawNlas,
    parseRawNlas,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
} from "./common.cp";
import { AddressMessage } from "./address.cp";
import {
    AddrLabelMessage,
    NeighbourMessage,
    NeighbourTableMessage,
    NsidMessage,
    PrefixMessage,
    RuleMessage,
    StatsMessage,
} from "./sub_messages.cp";

// --- LinkMessage (16-byte ifinfomsg + NLAs) ---
pub const LINK_HEADER_LEN: usize = 16;

pub struct LinkHeader {
    interface_family: AddressFamily = .unspec;
    index: u32 = 0;
    link_layer_type: u16 = 0;
    flags: u32 = 0;
    change_mask: u32 = 0;

    pub static fn parse(b: []const u8): LinkHeader! {
        if (b.len < LINK_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .interface_family = AddressFamily.fromRaw(b[0]),
            .link_layer_type = try readU16LeSafe(b[2..4]),
            .index = try readU32LeSafe(b[4..8]),
            .flags = try readU32LeSafe(b[8..12]),
            .change_mask = try readU32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.interface_family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(_.link_layer_type);
        try buf.writeU32Le(_.index);
        try buf.writeU32Le(_.flags);
        try buf.writeU32Le(_.change_mask);
    }
}

pub struct LinkMessage {
    header: LinkHeader = .{};
    attributes: std.ArrayListUnmanaged(RawRouteNla) = .empty;

    pub static fn init(): LinkMessage {
        return .{ .header = .{}, .attributes = .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeRawNlas(allocator, &_.attributes);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try _.header.emit(buf);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            try _.attributes.items[i].emit(buf);
            i += 1;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): LinkMessage! {
        if (payload.len == 4) {
            let msg = LinkMessage.init();
            msg.header.interface_family = AddressFamily.fromRaw(payload[0]);
            return msg;
        }
        const hdr = try LinkHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[LINK_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- RouteMessage (12-byte rtmsg + NLAs) ---
pub const ROUTE_HEADER_LEN: usize = 12;

pub struct RouteHeader {
    address_family: AddressFamily = .unspec;
    destination_prefix_length: u8 = 0;
    source_prefix_length: u8 = 0;
    tos: u8 = 0;
    table: u8 = 0;
    protocol: u8 = 0;
    scope: u8 = 0;
    kind: u8 = 0;
    flags: u32 = 0;

    pub static fn parse(b: []const u8): RouteHeader! {
        if (b.len < ROUTE_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .address_family = AddressFamily.fromRaw(b[0]),
            .destination_prefix_length = b[1],
            .source_prefix_length = b[2],
            .tos = b[3],
            .table = b[4],
            .protocol = b[5],
            .scope = b[6],
            .kind = b[7],
            .flags = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.address_family.toRaw());
        try buf.writeU8(_.destination_prefix_length);
        try buf.writeU8(_.source_prefix_length);
        try buf.writeU8(_.tos);
        try buf.writeU8(_.table);
        try buf.writeU8(_.protocol);
        try buf.writeU8(_.scope);
        try buf.writeU8(_.kind);
        try buf.writeU32Le(_.flags);
    }
}

pub struct RouteMessage {
    header: RouteHeader = .{};
    attributes: std.ArrayListUnmanaged(RawRouteNla) = .empty;

    pub static fn init(): RouteMessage {
        return .{ .header = .{}, .attributes = .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeRawNlas(allocator, &_.attributes);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try _.header.emit(buf);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            try _.attributes.items[i].emit(buf);
            i += 1;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): RouteMessage! {
        if (payload.len == 4) {
            let msg = RouteMessage.init();
            msg.header.address_family = AddressFamily.fromRaw(payload[0]);
            return msg;
        }
        const hdr = try RouteHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[ROUTE_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- TcMessage (20-byte tcmsg + NLAs) & TcActionMessage (4-byte tcamsg + NLAs) ---
pub const TC_HEADER_LEN: usize = 20;
pub const TC_ACTION_HEADER_LEN: usize = 4;

pub struct TcHandle {
    major: u16 = 0;
    minor: u16 = 0;

    pub static fn fromRaw(raw: u32): TcHandle {
        return .{
            .major = @intCast((raw >> 16) & 0xFFFF),
            .minor = @intCast(raw & 0xFFFF),
        };
    }

    pub fn toRaw(): u32 {
        return (@as(u32, _.major) << 16) | @as(u32, _.minor);
    }
}

pub struct TcHeader {
    family: AddressFamily = .unspec;
    index: i32 = 0;
    handle: TcHandle = .{};
    parent: TcHandle = .{};
    info: u32 = 0;

    pub static fn parse(b: []const u8): TcHeader! {
        if (b.len < TC_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .index = try readI32LeSafe(b[4..8]),
            .handle = TcHandle.fromRaw(try readU32LeSafe(b[8..12])),
            .parent = TcHandle.fromRaw(try readU32LeSafe(b[12..16])),
            .info = try readU32LeSafe(b[16..20]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
        try buf.writeI32Le(_.index);
        try buf.writeU32Le(_.handle.toRaw());
        try buf.writeU32Le(_.parent.toRaw());
        try buf.writeU32Le(_.info);
    }
}

pub struct TcMessage {
    header: TcHeader = .{};
    attributes: std.ArrayListUnmanaged(RawRouteNla) = .empty;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeRawNlas(allocator, &_.attributes);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try _.header.emit(buf);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            try _.attributes.items[i].emit(buf);
            i += 1;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TcMessage! {
        const hdr = try TcHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[TC_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

pub struct TcActionMessage {
    family: AddressFamily = .unspec;
    attributes: std.ArrayListUnmanaged(RawRouteNla) = .empty;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeRawNlas(allocator, &_.attributes);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            try _.attributes.items[i].emit(buf);
            i += 1;
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TcActionMessage! {
        if (payload.len < TC_ACTION_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        const attrs = try parseRawNlas(allocator, payload[TC_ACTION_HEADER_LEN..]);
        return .{
            .family = AddressFamily.fromRaw(payload[0]),
            .attributes = attrs,
        };
    }
}

/// Top-level RTNetlink message union implementing `netlink-packet-core`'s inner message contract
/// (`messageType`, `bufferLen`, `serialize`, `deserialize`, `deinit`).
pub const RouteNetlinkMessage = union(enum) {
    new_link: LinkMessage,
    del_link: LinkMessage,
    get_link: LinkMessage,
    set_link: LinkMessage,
    new_link_prop: LinkMessage,
    del_link_prop: LinkMessage,
    new_address: AddressMessage,
    del_address: AddressMessage,
    get_address: AddressMessage,
    new_address_label: AddrLabelMessage,
    del_address_label: AddrLabelMessage,
    get_address_label: AddrLabelMessage,
    new_route: RouteMessage,
    del_route: RouteMessage,
    get_route: RouteMessage,
    new_neighbour: NeighbourMessage,
    del_neighbour: NeighbourMessage,
    get_neighbour: NeighbourMessage,
    new_neighbour_table: NeighbourTableMessage,
    get_neighbour_table: NeighbourTableMessage,
    set_neighbour_table: NeighbourTableMessage,
    new_rule: RuleMessage,
    del_rule: RuleMessage,
    get_rule: RuleMessage,
    new_qdisc: TcMessage,
    del_qdisc: TcMessage,
    get_qdisc: TcMessage,
    new_traffic_class: TcMessage,
    del_traffic_class: TcMessage,
    get_traffic_class: TcMessage,
    new_traffic_filter: TcMessage,
    del_traffic_filter: TcMessage,
    get_traffic_filter: TcMessage,
    new_traffic_chain: TcMessage,
    del_traffic_chain: TcMessage,
    get_traffic_chain: TcMessage,
    new_traffic_action: TcActionMessage,
    del_traffic_action: TcActionMessage,
    get_traffic_action: TcActionMessage,
    new_prefix: PrefixMessage,
    new_nsid: NsidMessage,
    del_nsid: NsidMessage,
    get_nsid: NsidMessage,
    new_stats: StatsMessage,
    get_stats: StatsMessage,

    pub fn messageType(): u16 {
        return switch (_) {
            .new_link => RTM_NEWLINK,
            .del_link => RTM_DELLINK,
            .get_link => RTM_GETLINK,
            .set_link => RTM_SETLINK,
            .new_link_prop => RTM_NEWLINKPROP,
            .del_link_prop => RTM_DELLINKPROP,
            .new_address => RTM_NEWADDR,
            .del_address => RTM_DELADDR,
            .get_address => RTM_GETADDR,
            .new_address_label => RTM_NEWADDRLABEL,
            .del_address_label => RTM_DELADDRLABEL,
            .get_address_label => RTM_GETADDRLABEL,
            .new_route => RTM_NEWROUTE,
            .del_route => RTM_DELROUTE,
            .get_route => RTM_GETROUTE,
            .new_neighbour => RTM_NEWNEIGH,
            .del_neighbour => RTM_DELNEIGH,
            .get_neighbour => RTM_GETNEIGH,
            .new_neighbour_table => RTM_NEWNEIGHTBL,
            .get_neighbour_table => RTM_GETNEIGHTBL,
            .set_neighbour_table => RTM_SETNEIGHTBL,
            .new_rule => RTM_NEWRULE,
            .del_rule => RTM_DELRULE,
            .get_rule => RTM_GETRULE,
            .new_qdisc => RTM_NEWQDISC,
            .del_qdisc => RTM_DELQDISC,
            .get_qdisc => RTM_GETQDISC,
            .new_traffic_class => RTM_NEWTCLASS,
            .del_traffic_class => RTM_DELTCLASS,
            .get_traffic_class => RTM_GETTCLASS,
            .new_traffic_filter => RTM_NEWTFILTER,
            .del_traffic_filter => RTM_DELTFILTER,
            .get_traffic_filter => RTM_GETTFILTER,
            .new_traffic_chain => RTM_NEWCHAIN,
            .del_traffic_chain => RTM_DELCHAIN,
            .get_traffic_chain => RTM_GETCHAIN,
            .new_traffic_action => RTM_NEWACTION,
            .del_traffic_action => RTM_DELACTION,
            .get_traffic_action => RTM_GETACTION,
            .new_prefix => RTM_NEWPREFIX,
            .new_nsid => RTM_NEWNSID,
            .del_nsid => RTM_DELNSID,
            .get_nsid => RTM_GETNSID,
            .new_stats => RTM_NEWSTATS,
            .get_stats => RTM_GETSTATS,
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        switch (_) {
            .new_link, .del_link, .get_link, .set_link, .new_link_prop, .del_link_prop => |m| try m.emit(buf),
            .new_address, .del_address, .get_address => |m| try m.emit(buf),
            .new_address_label, .del_address_label, .get_address_label => |m| try m.emit(buf),
            .new_route, .del_route, .get_route => |m| try m.emit(buf),
            .new_neighbour, .del_neighbour, .get_neighbour => |m| try m.emit(buf),
            .new_neighbour_table, .get_neighbour_table, .set_neighbour_table => |m| try m.emit(buf),
            .new_rule, .del_rule, .get_rule => |m| try m.emit(buf),
            .new_qdisc, .del_qdisc, .get_qdisc, .new_traffic_class, .del_traffic_class, .get_traffic_class, .new_traffic_filter, .del_traffic_filter, .get_traffic_filter, .new_traffic_chain, .del_traffic_chain, .get_traffic_chain => |m| try m.emit(buf),
            .new_traffic_action, .del_traffic_action, .get_traffic_action => |m| try m.emit(buf),
            .new_prefix => |m| try m.emit(buf),
            .new_nsid, .del_nsid, .get_nsid => |m| try m.emit(buf),
            .new_stats, .get_stats => |m| try m.emit(buf),
        }
    }

    pub fn bufferLen(): usize {
        let tmp = RouteWireBuf.init(std.heap.page_allocator);
        defer tmp.deinit();
        _.emit(&tmp) catch return 0;
        return tmp.len();
    }

    pub fn serialize(out: []u8): void! {
        let tmp = RouteWireBuf.init(std.heap.page_allocator);
        defer tmp.deinit();
        try _.emit(&tmp);
        if (out.len < tmp.len()) return RouteDecodeErr.BufferTooSmall;
        @memcpy(out[0..tmp.len()], tmp.asSlice());
    }

    pub static fn deserialize(allocator: std.mem.Allocator, hdr: NetlinkHeader, payload: []const u8): RouteNetlinkMessage! {
        return switch (hdr.message_type) {
            RTM_NEWLINK => .{ .new_link = try LinkMessage.parse(allocator, payload) },
            RTM_DELLINK => .{ .del_link = try LinkMessage.parse(allocator, payload) },
            RTM_GETLINK => .{ .get_link = try LinkMessage.parse(allocator, payload) },
            RTM_SETLINK => .{ .set_link = try LinkMessage.parse(allocator, payload) },
            RTM_NEWLINKPROP => .{ .new_link_prop = try LinkMessage.parse(allocator, payload) },
            RTM_DELLINKPROP => .{ .del_link_prop = try LinkMessage.parse(allocator, payload) },
            RTM_NEWADDR => .{ .new_address = try AddressMessage.parse(allocator, payload) },
            RTM_DELADDR => .{ .del_address = try AddressMessage.parse(allocator, payload) },
            RTM_GETADDR => .{ .get_address = try AddressMessage.parse(allocator, payload) },
            RTM_NEWADDRLABEL => .{ .new_address_label = try AddrLabelMessage.parse(allocator, payload) },
            RTM_DELADDRLABEL => .{ .del_address_label = try AddrLabelMessage.parse(allocator, payload) },
            RTM_GETADDRLABEL => .{ .get_address_label = try AddrLabelMessage.parse(allocator, payload) },
            RTM_NEWROUTE => .{ .new_route = try RouteMessage.parse(allocator, payload) },
            RTM_DELROUTE => .{ .del_route = try RouteMessage.parse(allocator, payload) },
            RTM_GETROUTE => .{ .get_route = try RouteMessage.parse(allocator, payload) },
            RTM_NEWNEIGH => .{ .new_neighbour = try NeighbourMessage.parse(allocator, payload) },
            RTM_DELNEIGH => .{ .del_neighbour = try NeighbourMessage.parse(allocator, payload) },
            RTM_GETNEIGH => .{ .get_neighbour = try NeighbourMessage.parse(allocator, payload) },
            RTM_NEWNEIGHTBL => .{ .new_neighbour_table = try NeighbourTableMessage.parse(allocator, payload) },
            RTM_GETNEIGHTBL => .{ .get_neighbour_table = try NeighbourTableMessage.parse(allocator, payload) },
            RTM_SETNEIGHTBL => .{ .set_neighbour_table = try NeighbourTableMessage.parse(allocator, payload) },
            RTM_NEWRULE => .{ .new_rule = try RuleMessage.parse(allocator, payload) },
            RTM_DELRULE => .{ .del_rule = try RuleMessage.parse(allocator, payload) },
            RTM_GETRULE => .{ .get_rule = try RuleMessage.parse(allocator, payload) },
            RTM_NEWQDISC => .{ .new_qdisc = try TcMessage.parse(allocator, payload) },
            RTM_DELQDISC => .{ .del_qdisc = try TcMessage.parse(allocator, payload) },
            RTM_GETQDISC => .{ .get_qdisc = try TcMessage.parse(allocator, payload) },
            RTM_NEWTCLASS => .{ .new_traffic_class = try TcMessage.parse(allocator, payload) },
            RTM_DELTCLASS => .{ .del_traffic_class = try TcMessage.parse(allocator, payload) },
            RTM_GETTCLASS => .{ .get_traffic_class = try TcMessage.parse(allocator, payload) },
            RTM_NEWTFILTER => .{ .new_traffic_filter = try TcMessage.parse(allocator, payload) },
            RTM_DELTFILTER => .{ .del_traffic_filter = try TcMessage.parse(allocator, payload) },
            RTM_GETTFILTER => .{ .get_traffic_filter = try TcMessage.parse(allocator, payload) },
            RTM_NEWCHAIN => .{ .new_traffic_chain = try TcMessage.parse(allocator, payload) },
            RTM_DELCHAIN => .{ .del_traffic_chain = try TcMessage.parse(allocator, payload) },
            RTM_GETCHAIN => .{ .get_traffic_chain = try TcMessage.parse(allocator, payload) },
            RTM_NEWACTION => .{ .new_traffic_action = try TcActionMessage.parse(allocator, payload) },
            RTM_DELACTION => .{ .del_traffic_action = try TcActionMessage.parse(allocator, payload) },
            RTM_GETACTION => .{ .get_traffic_action = try TcActionMessage.parse(allocator, payload) },
            RTM_NEWPREFIX => .{ .new_prefix = try PrefixMessage.parse(allocator, payload) },
            RTM_NEWNSID => .{ .new_nsid = try NsidMessage.parse(allocator, payload) },
            RTM_DELNSID => .{ .del_nsid = try NsidMessage.parse(allocator, payload) },
            RTM_GETNSID => .{ .get_nsid = try NsidMessage.parse(allocator, payload) },
            RTM_NEWSTATS => .{ .new_stats = try StatsMessage.parse(allocator, payload) },
            RTM_GETSTATS => .{ .get_stats = try StatsMessage.parse(allocator, payload) },
            else => RouteDecodeErr.InvalidMessageType,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .new_link, .del_link, .get_link, .set_link, .new_link_prop, .del_link_prop => |*m| m.deinit(allocator),
            .new_address, .del_address, .get_address => |*m| m.deinit(allocator),
            .new_address_label, .del_address_label, .get_address_label => |*m| m.deinit(allocator),
            .new_route, .del_route, .get_route => |*m| m.deinit(allocator),
            .new_neighbour, .del_neighbour, .get_neighbour => |*m| m.deinit(allocator),
            .new_neighbour_table, .get_neighbour_table, .set_neighbour_table => |*m| m.deinit(allocator),
            .new_rule, .del_rule, .get_rule => |*m| m.deinit(allocator),
            .new_qdisc, .del_qdisc, .get_qdisc, .new_traffic_class, .del_traffic_class, .get_traffic_class, .new_traffic_filter, .del_traffic_filter, .get_traffic_filter, .new_traffic_chain, .del_traffic_chain, .get_traffic_chain => |*m| m.deinit(allocator),
            .new_traffic_action, .del_traffic_action, .get_traffic_action => |*m| m.deinit(allocator),
            .new_prefix => |*m| m.deinit(allocator),
            .new_nsid, .del_nsid, .get_nsid => |*m| m.deinit(allocator),
            .new_stats, .get_stats => |*m| m.deinit(allocator),
        }
    }
};
