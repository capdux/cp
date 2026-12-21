// Core RTNetlink types, AddressFamily, IpProtocol, wire helpers, and netlink-packet-core bridge.
const std = @import("std");
import {
    DefaultNla,
    NlaBuffer,
    NlasIterator,
    NetlinkDecodeErr,
    nlaAlign,
    emitU16Le,
    emitU32Le,
    parseU16Le,
    parseU32Le,
    parseI32Le,
    parseString,
} from "netlink-packet-core";

/// Error set for RTNetlink packet decoding and encoding.
pub const RouteDecodeErr = error{
    BufferTooSmall,
    InvalidHeader,
    InvalidAttribute,
    InvalidAddressFamily,
    InvalidMessageType,
    InvalidLength,
    InvalidIpAddress,
    InvalidUtf8,
    OutOfMemory,
};

/// RTNetlink message type constants (`RTM_*`).
pub const RTM_NEWLINK: u16 = 16;
pub const RTM_DELLINK: u16 = 17;
pub const RTM_GETLINK: u16 = 18;
pub const RTM_SETLINK: u16 = 19;
pub const RTM_NEWADDR: u16 = 20;
pub const RTM_DELADDR: u16 = 21;
pub const RTM_GETADDR: u16 = 22;
pub const RTM_NEWROUTE: u16 = 24;
pub const RTM_DELROUTE: u16 = 25;
pub const RTM_GETROUTE: u16 = 26;
pub const RTM_NEWNEIGH: u16 = 28;
pub const RTM_DELNEIGH: u16 = 29;
pub const RTM_GETNEIGH: u16 = 30;
pub const RTM_NEWRULE: u16 = 32;
pub const RTM_DELRULE: u16 = 33;
pub const RTM_GETRULE: u16 = 34;
pub const RTM_NEWQDISC: u16 = 36;
pub const RTM_DELQDISC: u16 = 37;
pub const RTM_GETQDISC: u16 = 38;
pub const RTM_NEWTCLASS: u16 = 40;
pub const RTM_DELTCLASS: u16 = 41;
pub const RTM_GETTCLASS: u16 = 42;
pub const RTM_NEWTFILTER: u16 = 44;
pub const RTM_DELTFILTER: u16 = 45;
pub const RTM_GETTFILTER: u16 = 46;
pub const RTM_NEWACTION: u16 = 48;
pub const RTM_DELACTION: u16 = 49;
pub const RTM_GETACTION: u16 = 50;
pub const RTM_NEWPREFIX: u16 = 52;
pub const RTM_NEWNEIGHTBL: u16 = 64;
pub const RTM_GETNEIGHTBL: u16 = 66;
pub const RTM_SETNEIGHTBL: u16 = 67;
pub const RTM_NEWADDRLABEL: u16 = 72;
pub const RTM_DELADDRLABEL: u16 = 73;
pub const RTM_GETADDRLABEL: u16 = 74;
pub const RTM_NEWNSID: u16 = 88;
pub const RTM_DELNSID: u16 = 89;
pub const RTM_GETNSID: u16 = 90;
pub const RTM_NEWSTATS: u16 = 92;
pub const RTM_GETSTATS: u16 = 94;
pub const RTM_NEWCHAIN: u16 = 100;
pub const RTM_DELCHAIN: u16 = 101;
pub const RTM_GETCHAIN: u16 = 102;
pub const RTM_NEWLINKPROP: u16 = 108;
pub const RTM_DELLINKPROP: u16 = 109;

/// Linux Address Family (`AF_*`).
pub const AddressFamily = enum(u8) {
    unspec = 0,
    local = 1,
    inet = 2,
    ax25 = 3,
    ipx = 4,
    appletalk = 5,
    netrom = 6,
    bridge = 7,
    atmpvc = 8,
    x25 = 9,
    inet6 = 10,
    rose = 11,
    decnet = 12,
    netbeui = 13,
    security = 14,
    key = 15,
    netlink = 16,
    packet = 17,
    ash = 18,
    econet = 19,
    atmsvc = 20,
    rds = 21,
    sna = 22,
    irda = 23,
    pppox = 24,
    wanpipe = 25,
    llc = 26,
    ib = 27,
    mpls = 28,
    can = 29,
    tipc = 30,
    bluetooth = 31,
    iucv = 32,
    rxrpc = 33,
    isdn = 34,
    phonet = 35,
    ieee802154 = 36,
    caif = 37,
    alg = 38,
    nfc = 39,
    vsock = 40,
    kcm = 41,
    qipcrtr = 42,
    smc = 43,
    xdp = 44,
    mctp = 45,
    other = 255,

    pub static fn fromRaw(v: u8): AddressFamily {
        return switch (v) {
            0 => .unspec,
            1 => .local,
            2 => .inet,
            3 => .ax25,
            4 => .ipx,
            5 => .appletalk,
            6 => .netrom,
            7 => .bridge,
            8 => .atmpvc,
            9 => .x25,
            10 => .inet6,
            11 => .rose,
            12 => .decnet,
            13 => .netbeui,
            14 => .security,
            15 => .key,
            16 => .netlink,
            17 => .packet,
            18 => .ash,
            19 => .econet,
            20 => .atmsvc,
            21 => .rds,
            22 => .sna,
            23 => .irda,
            24 => .pppox,
            25 => .wanpipe,
            26 => .llc,
            27 => .ib,
            28 => .mpls,
            29 => .can,
            30 => .tipc,
            31 => .bluetooth,
            32 => .iucv,
            33 => .rxrpc,
            34 => .isdn,
            35 => .phonet,
            36 => .ieee802154,
            37 => .caif,
            38 => .alg,
            39 => .nfc,
            40 => .vsock,
            41 => .kcm,
            42 => .qipcrtr,
            43 => .smc,
            44 => .xdp,
            45 => .mctp,
            else => .other,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unspec => "AF_UNSPEC",
            .local => "AF_UNIX",
            .inet => "AF_INET",
            .inet6 => "AF_INET6",
            .bridge => "AF_BRIDGE",
            .netlink => "AF_NETLINK",
            .packet => "AF_PACKET",
            .mpls => "AF_MPLS",
            .can => "AF_CAN",
            .vsock => "AF_VSOCK",
            .xdp => "AF_XDP",
            else => "AF_OTHER",
        };
    }
};

/// IP transport protocol numbers (`IPPROTO_*`).
pub const IpProtocol = struct {
    pub const HOPOPTS: u8 = 0;
    pub const ICMP: u8 = 1;
    pub const IGMP: u8 = 2;
    pub const IPIP: u8 = 4;
    pub const TCP: u8 = 6;
    pub const EGP: u8 = 8;
    pub const PUP: u8 = 12;
    pub const UDP: u8 = 17;
    pub const IDP: u8 = 22;
    pub const TP: u8 = 29;
    pub const DCCP: u8 = 33;
    pub const IPV6: u8 = 41;
    pub const RSVP: u8 = 46;
    pub const GRE: u8 = 47;
    pub const ESP: u8 = 50;
    pub const AH: u8 = 51;
    pub const ICMPV6: u8 = 58;
    pub const MTP: u8 = 92;
    pub const BEETPH: u8 = 94;
    pub const ENCAP: u8 = 98;
    pub const PIM: u8 = 103;
    pub const COMP: u8 = 108;
    pub const SCTP: u8 = 132;
    pub const UDPLITE: u8 = 136;
    pub const MPLS: u8 = 137;
    pub const ETHERNET: u8 = 143;
    pub const RAW: u8 = 255;
};

/// IPv4 or IPv6 address payload used across RTNetlink attributes.
pub const RouteIpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,

    pub static fn fromBytes(bytes: []const u8): RouteIpAddr! {
        if (bytes.len == 4) {
            return .{ .v4 = .{ bytes[0], bytes[1], bytes[2], bytes[3] } };
        }
        if (bytes.len == 16) {
            let out: [16]u8 = undefined;
            @memcpy(&out, bytes);
            return .{ .v6 = out };
        }
        return RouteDecodeErr.InvalidIpAddress;
    }

    pub fn byteLen(): usize {
        return switch (_) {
            .v4 => 4,
            .v6 => 16,
        };
    }

    pub fn writeBytes(dst: []u8): void! {
        const n = _.byteLen();
        if (dst.len < n) return RouteDecodeErr.BufferTooSmall;
        switch (_) {
            .v4 => |a| @memcpy(dst[0..4], &a),
            .v6 => |a| @memcpy(dst[0..16], &a),
        }
    }

    pub fn eql(other: RouteIpAddr): bool {
        return switch (_) {
            .v4 => |a| switch (other) {
                .v4 => |b| std.mem.eql(u8, &a, &b),
                .v6 => false,
            },
            .v6 => |a| switch (other) {
                .v6 => |b| std.mem.eql(u8, &a, &b),
                .v4 => false,
            },
        };
    }
};

/// Wire buffer helper for serializing RTNetlink headers & NLA streams.
pub struct RouteWireBuf {
    allocator: std.mem.Allocator;
    data: std.ArrayListUnmanaged(u8);

    pub static fn init(allocator: std.mem.Allocator): RouteWireBuf {
        return .{ .allocator = allocator, .data = .empty };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.data.items.len;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }

    pub fn writeU8(*_, v: u8): void! {
        try _.data.append(_.allocator, v);
    }

    pub fn writeU16Le(*_, v: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, v, .little);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeU16Be(*_, v: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, v, .big);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeU32Le(*_, v: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, v, .little);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeI32Le(*_, v: i32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(i32, &b, v, .little);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeU32Be(*_, v: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, v, .big);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeU64Le(*_, v: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, v, .little);
        try _.data.appendSlice(_.allocator, &b);
    }

    pub fn writeSlice(*_, s: []const u8): void! {
        try _.data.appendSlice(_.allocator, s);
    }

    pub fn writeNla(*_, kind: u16, payload: []const u8): void! {
        const unaligned: usize = 4 + payload.len;
        const aligned: usize = nlaAlign(unaligned);
        try _.writeU16Le(@intCast(unaligned));
        try _.writeU16Le(kind);
        try _.writeSlice(payload);
        let pad = aligned - unaligned;
        while (pad > 0) {
            try _.writeU8(0);
            pad -= 1;
        }
    }

    pub fn writeNlaU8(*_, kind: u16, val: u8): void! {
        const b: [1]u8 = [val];
        try _.writeNla(kind, &b);
    }

    pub fn writeNlaU16(*_, kind: u16, val: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, val, .little);
        try _.writeNla(kind, &b);
    }

    pub fn writeNlaU32(*_, kind: u16, val: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, val, .little);
        try _.writeNla(kind, &b);
    }

    pub fn writeNlaI32(*_, kind: u16, val: i32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(i32, &b, val, .little);
        try _.writeNla(kind, &b);
    }

    pub fn writeNlaU64(*_, kind: u16, val: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, val, .little);
        try _.writeNla(kind, &b);
    }

    pub fn writeNlaString(*_, kind: u16, text: []const u8): void! {
        let tmp = try unsafe { _.allocator.alloc(u8, text.len + 1) };
        defer { unsafe { _.allocator.free(tmp); } }
        @memcpy(tmp[0..text.len], text);
        tmp[text.len] = 0;
        try _.writeNla(kind, tmp);
    }

    pub fn toOwnedSlice(*_): ([]u8)! {
        return _.data.toOwnedSlice(_.allocator);
    }
}

/// Owned raw NLA attribute container used for round-trip preservation of unknown or generic NLAs.
pub struct RawRouteNla {
    kind: u16;
    value: []u8;

    pub static fn init(allocator: std.mem.Allocator, kind: u16, val: []const u8): RawRouteNla! {
        return .{
            .kind = kind,
            .value = try unsafe { allocator.dupe(u8, val) },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.value); }
    }

    pub fn alignedLen(): usize {
        return nlaAlign(4 + _.value.len);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeNla(_.kind, _.value);
    }
}

/// Parse all NLAs from `payload` into a list of `RawRouteNla` using `netlink-packet-core::NlasIterator`.
pub fn parseRawNlas(allocator: std.mem.Allocator, payload: []const u8): std.ArrayListUnmanaged(RawRouteNla)! {
    let out: std.ArrayListUnmanaged(RawRouteNla) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            out.items[i].deinit(allocator);
            i += 1;
        }
        out.deinit(allocator);
    }

    let iter = NlasIterator.init(payload);
    while (nla := iter.next() catch return RouteDecodeErr.InvalidAttribute) {
        try out.append(allocator, try RawRouteNla.init(allocator, nla.kind(), nla.value()));
    }
    return out;
}

pub fn freeRawNlas(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged(RawRouteNla)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(allocator);
        i += 1;
    }
    list.deinit(allocator);
}

pub fn findRawNla(list: []const RawRouteNla, kind: u16): RawRouteNla? {
    let i: usize = 0;
    while (i < list.len) {
        if (list[i].kind == kind) return list[i];
        i += 1;
    }
    return null;
}

pub fn readU16LeSafe(b: []const u8): u16! {
    return parseU16Le(b) catch return RouteDecodeErr.BufferTooSmall;
}

pub fn readU32LeSafe(b: []const u8): u32! {
    return parseU32Le(b) catch return RouteDecodeErr.BufferTooSmall;
}

pub fn readI32LeSafe(b: []const u8): i32! {
    return parseI32Le(b) catch return RouteDecodeErr.BufferTooSmall;
}

pub fn readU64LeSafe(b: []const u8): u64! {
    if (b.len < 8) return RouteDecodeErr.BufferTooSmall;
    return std.mem.readInt(u64, b[0..8], .little);
}

pub fn readCStringSafe(b: []const u8): []const u8 {
    const end = std.mem.indexOfScalar(u8, b, 0) orelse b.len;
    return b[0..end];
}
