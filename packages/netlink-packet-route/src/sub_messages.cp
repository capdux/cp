// RTNetlink AddrLabelMessage, NsidMessage, PrefixMessage, NeighbourMessage, NeighbourTableMessage, RuleMessage, StatsMessage.
const std = @import("std");
import { NlasIterator } from "netlink-packet-core";
import {
    AddressFamily,
    RawRouteNla,
    RouteDecodeErr,
    RouteIpAddr,
    RouteWireBuf,
    freeRawNlas,
    parseRawNlas,
    readCStringSafe,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
    readU64LeSafe,
} from "./common.cp";

// --- AddrLabel (RTM_NEWADDRLABEL / DELADDRLABEL / GETADDRLABEL) ---
pub const ADDRLABEL_HEADER_LEN: usize = 8;
pub const IFAL_ADDRESS: u16 = 1;
pub const IFAL_LABEL: u16 = 2;

pub struct AddrLabelHeader {
    family: AddressFamily = .unspec;
    prefix_len: u8 = 0;
    flags: u8 = 0;
    index: u32 = 0;

    pub static fn parse(b: []const u8): AddrLabelHeader! {
        if (b.len < ADDRLABEL_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .prefix_len = b[2],
            .flags = b[3],
            .index = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU8(_.prefix_len);
        try buf.writeU8(_.flags);
        try buf.writeU32Le(_.index);
    }
}

pub struct AddrLabelMessage {
    header: AddrLabelHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): AddrLabelMessage! {
        const hdr = try AddrLabelHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[ADDRLABEL_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- NSID (RTM_NEWNSID / DELNSID / GETNSID) ---
pub const NSID_HEADER_LEN: usize = 4;
pub const NETNSA_NSID: u16 = 1;
pub const NETNSA_PID: u16 = 2;
pub const NETNSA_FD: u16 = 3;
pub const NETNSA_TARGET_NSID: u16 = 4;
pub const NETNSA_CURRENT_NSID: u16 = 5;

pub struct NsidHeader {
    family: AddressFamily = .unspec;

    pub static fn parse(b: []const u8): NsidHeader! {
        if (b.len < NSID_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{ .family = AddressFamily.fromRaw(b[0]) };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU8(0);
        try buf.writeU8(0);
    }
}

pub struct NsidMessage {
    header: NsidHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): NsidMessage! {
        const hdr = try NsidHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[NSID_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- Prefix (RTM_NEWPREFIX) ---
pub const PREFIX_HEADER_LEN: usize = 12;
pub const PREFIX_ADDRESS: u16 = 1;
pub const PREFIX_CACHEINFO: u16 = 2;

pub struct PrefixHeader {
    family: AddressFamily = .inet6;
    ifindex: i32 = 0;
    prefix_type: u8 = 0;
    prefix_len: u8 = 0;
    flags: u8 = 0;

    pub static fn parse(b: []const u8): PrefixHeader! {
        if (b.len < PREFIX_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .ifindex = try readI32LeSafe(b[4..8]),
            .prefix_type = b[8],
            .prefix_len = b[9],
            .flags = b[10],
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
        try buf.writeI32Le(_.ifindex);
        try buf.writeU8(_.prefix_type);
        try buf.writeU8(_.prefix_len);
        try buf.writeU8(_.flags);
        try buf.writeU8(0);
    }
}

pub struct PrefixMessage {
    header: PrefixHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): PrefixMessage! {
        const hdr = try PrefixHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[PREFIX_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- Neighbour (RTM_NEWNEIGH / DELNEIGH / GETNEIGH) ---
pub const NEIGHBOUR_HEADER_LEN: usize = 12;

pub struct NeighbourHeader {
    family: AddressFamily = .unspec;
    ifindex: u32 = 0;
    state: u16 = 0;
    flags: u8 = 0;
    kind: u8 = 0;

    pub static fn parse(b: []const u8): NeighbourHeader! {
        if (b.len < NEIGHBOUR_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .ifindex = try readU32LeSafe(b[4..8]),
            .state = try readU16LeSafe(b[8..10]),
            .flags = b[10],
            .kind = b[11],
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
        try buf.writeU32Le(_.ifindex);
        try buf.writeU16Le(_.state);
        try buf.writeU8(_.flags);
        try buf.writeU8(_.kind);
    }
}

pub struct NeighbourMessage {
    header: NeighbourHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): NeighbourMessage! {
        const hdr = try NeighbourHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[NEIGHBOUR_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- NeighbourTable (RTM_NEWNEIGHTBL / GETNEIGHTBL / SETNEIGHTBL) ---
pub const NEIGHBOUR_TABLE_HEADER_LEN: usize = 4;

pub struct NeighbourTableHeader {
    family: AddressFamily = .unspec;

    pub static fn parse(b: []const u8): NeighbourTableHeader! {
        if (b.len < NEIGHBOUR_TABLE_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{ .family = AddressFamily.fromRaw(b[0]) };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
    }
}

pub struct NeighbourTableMessage {
    header: NeighbourTableHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): NeighbourTableMessage! {
        const hdr = try NeighbourTableHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[NEIGHBOUR_TABLE_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- Rule (RTM_NEWRULE / DELRULE / GETRULE) ---
pub const RULE_HEADER_LEN: usize = 12;

pub struct RuleHeader {
    family: AddressFamily = .unspec;
    dst_len: u8 = 0;
    src_len: u8 = 0;
    tos: u8 = 0;
    table: u8 = 0;
    action: u8 = 0;
    flags: u32 = 0;

    pub static fn parse(b: []const u8): RuleHeader! {
        if (b.len < RULE_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .dst_len = b[1],
            .src_len = b[2],
            .tos = b[3],
            .table = b[4],
            .action = b[7],
            .flags = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(_.dst_len);
        try buf.writeU8(_.src_len);
        try buf.writeU8(_.tos);
        try buf.writeU8(_.table);
        try buf.writeU8(0);
        try buf.writeU8(0);
        try buf.writeU8(_.action);
        try buf.writeU32Le(_.flags);
    }
}

pub struct RuleMessage {
    header: RuleHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): RuleMessage! {
        const hdr = try RuleHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[RULE_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}

// --- Stats (RTM_NEWSTATS / GETSTATS) ---
pub const STATS_HEADER_LEN: usize = 12;

pub struct StatsHeader {
    family: AddressFamily = .unspec;
    ifindex: u32 = 0;
    filter_mask: u32 = 0;

    pub static fn parse(b: []const u8): StatsHeader! {
        if (b.len < STATS_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .ifindex = try readU32LeSafe(b[4..8]),
            .filter_mask = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(0);
        try buf.writeU16Le(0);
        try buf.writeU32Le(_.ifindex);
        try buf.writeU32Le(_.filter_mask);
    }
}

pub struct StatsMessage {
    header: StatsHeader = .{};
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): StatsMessage! {
        const hdr = try StatsHeader.parse(payload);
        const attrs = try parseRawNlas(allocator, payload[STATS_HEADER_LEN..]);
        return .{ .header = hdr, .attributes = attrs };
    }
}
