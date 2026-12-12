// RTNetlink AddressMessage, AddressHeader, AddressScope, AddressFlags, AddressCacheInfo, and AddressAttribute.
const std = @import("std");
import { NlasIterator, nlaAlign } from "netlink-packet-core";
import {
    AddressFamily,
    RawRouteNla,
    RouteDecodeErr,
    RouteIpAddr,
    RouteWireBuf,
    readCStringSafe,
    readI32LeSafe,
    readU32LeSafe,
} from "./common.cp";

pub const ADDRESS_HEADER_LEN: usize = 8;

/// `IFA_*` address attribute IDs.
pub const IFA_UNSPEC: u16 = 0;
pub const IFA_ADDRESS: u16 = 1;
pub const IFA_LOCAL: u16 = 2;
pub const IFA_LABEL: u16 = 3;
pub const IFA_BROADCAST: u16 = 4;
pub const IFA_ANYCAST: u16 = 5;
pub const IFA_CACHEINFO: u16 = 6;
pub const IFA_MULTICAST: u16 = 7;
pub const IFA_FLAGS: u16 = 8;
pub const IFA_RT_PRIORITY: u16 = 9;
pub const IFA_TARGET_NETNSID: u16 = 10;
pub const IFA_PROTO: u16 = 11;

/// `IFA_F_*` address flag constants.
pub const IFA_F_SECONDARY: u32 = 0x01;
pub const IFA_F_NODAD: u32 = 0x02;
pub const IFA_F_OPTIMISTIC: u32 = 0x04;
pub const IFA_F_DADFAILED: u32 = 0x08;
pub const IFA_F_HOMEADDRESS: u32 = 0x10;
pub const IFA_F_DEPRECATED: u32 = 0x20;
pub const IFA_F_TENTATIVE: u32 = 0x40;
pub const IFA_F_PERMANENT: u32 = 0x80;
pub const IFA_F_MANAGETEMPADDR: u32 = 0x100;
pub const IFA_F_NOPREFIXROUTE: u32 = 0x200;
pub const IFA_F_MCAUTOJOIN: u32 = 0x400;
pub const IFA_F_STABLE_PRIVACY: u32 = 0x800;

/// Address scope (`RT_SCOPE_*`).
pub const AddressScope = enum(u8) {
    universe = 0,
    site = 200,
    link = 253,
    host = 254,
    nowhere = 255,
    other = 1,

    pub static fn fromRaw(v: u8): AddressScope {
        return switch (v) {
            0 => .universe,
            200 => .site,
            253 => .link,
            254 => .host,
            255 => .nowhere,
            else => .other,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }
};

/// 16-byte `ifa_cacheinfo`.
pub struct AddressCacheInfo {
    ifa_preferred: u32 = 0xFFFF_FFFF;
    ifa_valid: u32 = 0xFFFF_FFFF;
    cstamp: u32 = 0;
    tstamp: u32 = 0;

    pub const WIRE_LEN: usize = 16;

    pub static fn parse(b: []const u8): AddressCacheInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .ifa_preferred = try readU32LeSafe(b[0..4]),
            .ifa_valid = try readU32LeSafe(b[4..8]),
            .cstamp = try readU32LeSafe(b[8..12]),
            .tstamp = try readU32LeSafe(b[12..16]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.ifa_preferred);
        try buf.writeU32Le(_.ifa_valid);
        try buf.writeU32Le(_.cstamp);
        try buf.writeU32Le(_.tstamp);
    }
}

/// 8-byte `ifaddrmsg` header.
pub struct AddressHeader {
    family: AddressFamily = .unspec;
    prefix_len: u8 = 0;
    flags: u8 = 0;
    scope: AddressScope = .universe;
    index: u32 = 0;

    pub static fn parse(b: []const u8): AddressHeader! {
        if (b.len < ADDRESS_HEADER_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .family = AddressFamily.fromRaw(b[0]),
            .prefix_len = b[1],
            .flags = b[2],
            .scope = AddressScope.fromRaw(b[3]),
            .index = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU8(_.family.toRaw());
        try buf.writeU8(_.prefix_len);
        try buf.writeU8(_.flags);
        try buf.writeU8(_.scope.toRaw());
        try buf.writeU32Le(_.index);
    }
}

/// Typed RTNetlink Address attribute (`IFA_*`).
pub const AddressAttribute = union(enum) {
    address: RouteIpAddr,
    local: RouteIpAddr,
    label: []u8,
    broadcast: [4]u8,
    anycast: RouteIpAddr,
    cache_info: AddressCacheInfo,
    multicast: RouteIpAddr,
    flags: u32,
    rt_priority: u32,
    target_netnsid: i32,
    proto: u8,
    other: RawRouteNla,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .label => |s| allocator.free(s),
            .other => |*raw| raw.deinit(allocator),
            else => {},
        }
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        switch (_) {
            .address => |ip| {
                let tmp: [16]u8 = undefined;
                try ip.writeBytes(&tmp);
                try buf.writeNla(IFA_ADDRESS, tmp[0..ip.byteLen()]);
            },
            .local => |ip| {
                let tmp: [16]u8 = undefined;
                try ip.writeBytes(&tmp);
                try buf.writeNla(IFA_LOCAL, tmp[0..ip.byteLen()]);
            },
            .label => |s| try buf.writeNlaString(IFA_LABEL, s),
            .broadcast => |b4| try buf.writeNla(IFA_BROADCAST, &b4),
            .anycast => |ip| {
                let tmp: [16]u8 = undefined;
                try ip.writeBytes(&tmp);
                try buf.writeNla(IFA_ANYCAST, tmp[0..ip.byteLen()]);
            },
            .cache_info => |ci| {
                let tmp = RouteWireBuf.init(buf.allocator);
                defer tmp.deinit();
                try ci.emit(&tmp);
                try buf.writeNla(IFA_CACHEINFO, tmp.asSlice());
            },
            .multicast => |ip| {
                let tmp: [16]u8 = undefined;
                try ip.writeBytes(&tmp);
                try buf.writeNla(IFA_MULTICAST, tmp[0..ip.byteLen()]);
            },
            .flags => |f| try buf.writeNlaU32(IFA_FLAGS, f),
            .rt_priority => |p| try buf.writeNlaU32(IFA_RT_PRIORITY, p),
            .target_netnsid => |ns| try buf.writeNlaI32(IFA_TARGET_NETNSID, ns),
            .proto => |pr| try buf.writeNlaU8(IFA_PROTO, pr),
            .other => |raw| try raw.emit(buf),
        }
    }

    pub static fn parse(allocator: std.mem.Allocator, kind: u16, val: []const u8): AddressAttribute! {
        return switch (kind) {
            IFA_ADDRESS => .{ .address = try RouteIpAddr.fromBytes(val) },
            IFA_LOCAL => .{ .local = try RouteIpAddr.fromBytes(val) },
            IFA_LABEL => .{ .label = try allocator.dupe(u8, readCStringSafe(val)) },
            IFA_BROADCAST => blk: {
                if (val.len < 4) return RouteDecodeErr.InvalidIpAddress;
                break :blk .{ .broadcast = [val[0], val[1], val[2], val[3]] };
            },
            IFA_ANYCAST => .{ .anycast = try RouteIpAddr.fromBytes(val) },
            IFA_CACHEINFO => .{ .cache_info = try AddressCacheInfo.parse(val) },
            IFA_MULTICAST => .{ .multicast = try RouteIpAddr.fromBytes(val) },
            IFA_FLAGS => .{ .flags = try readU32LeSafe(val) },
            IFA_RT_PRIORITY => .{ .rt_priority = try readU32LeSafe(val) },
            IFA_TARGET_NETNSID => .{ .target_netnsid = try readI32LeSafe(val) },
            IFA_PROTO => blk: {
                if (val.len < 1) return RouteDecodeErr.BufferTooSmall;
                break :blk .{ .proto = val[0] };
            },
            else => .{ .other = try RawRouteNla.init(allocator, kind, val) },
        };
    }
};

/// Full RTNetlink Address message (`RTM_NEWADDR`, `RTM_DELADDR`, `RTM_GETADDR`).
pub struct AddressMessage {
    header: AddressHeader = .{};
    attributes: std.ArrayListUnmanaged(AddressAttribute) = .{};

    pub static fn init(): AddressMessage {
        return .{ .header = .{}, .attributes = .{} };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            _.attributes.items[i].deinit(allocator);
            i += 1;
        }
        _.attributes.deinit(allocator);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try _.header.emit(buf);
        let i: usize = 0;
        while (i < _.attributes.items.len) {
            try _.attributes.items[i].emit(buf);
            i += 1;
        }
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): AddressMessage! {
        if (payload.len == 4) {
            // iproute2 short RTM_GETADDR hack (1-byte family + 3 pad bytes)
            let msg = AddressMessage.init();
            msg.header.family = AddressFamily.fromRaw(payload[0]);
            return msg;
        }
        const hdr = try AddressHeader.parse(payload);
        let msg = AddressMessage{
            .header = hdr,
            .attributes = .{},
        };
        errdefer msg.deinit(allocator);

        let iter = NlasIterator.init(payload[ADDRESS_HEADER_LEN..]);
        while (nla_res := iter.next()) {
            const nla = nla_res catch return RouteDecodeErr.InvalidAttribute;
            const attr = try AddressAttribute.parse(allocator, nla.kind(), nla.value());
            try msg.attributes.append(allocator, attr);
        }
        return msg;
    }
}
