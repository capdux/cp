// RTNetlink Tunnel/VLAN/VXLAN/Geneve/GRE/WireGuard/MacSec link info codec part 3.
const std = @import("std");
import {
    RawRouteNla,
    RouteDecodeErr,
    RouteWireBuf,
    findRawNla,
    freeRawNlas,
    parseRawNlas,
    readCStringSafe,
    readI32LeSafe,
    readU16LeSafe,
    readU32LeSafe,
    readU64LeSafe,
} from "./common.cp";

pub const TunnelConstsC = struct {
    pub const IFLA_NETKIT_TAILROOM: u16 = 9;
    pub const RMNET_FLAGS_INGRESS_DEAGGREGATION: u32 = 1 << 0;
    pub const RMNET_FLAGS_INGRESS_MAP_COMMANDS: u32 = 1 << 1;
    pub const RMNET_FLAGS_INGRESS_MAP_CKSUMV4: u32 = 1 << 2;
    pub const RMNET_FLAGS_EGRESS_MAP_CKSUMV4: u32 = 1 << 3;
    pub const RMNET_FLAGS_INGRESS_MAP_CKSUMV5: u32 = 1 << 4;
    pub const RMNET_FLAGS_EGRESS_MAP_CKSUMV5: u32 = 1 << 5;
    pub const VLAN_FLAG_REORDER_HDR: u32 = 0x1;
    pub const VLAN_FLAG_GVRP: u32 = 0x2;
    pub const VLAN_FLAG_LOOSE_BINDING: u32 = 0x4;
    pub const VLAN_FLAG_MVRP: u32 = 0x8;
    pub const IFLA_VLAN_ID: u16 = 1;
    pub const IFLA_VLAN_FLAGS: u16 = 2;
    pub const IFLA_VLAN_EGRESS_QOS: u16 = 3;
    pub const IFLA_VLAN_INGRESS_QOS: u16 = 4;
    pub const IFLA_VLAN_PROTOCOL: u16 = 5;
    pub const IFLA_VLAN_QOS_MAPPING: u16 = 1;
    pub const IFLA_VRF_TABLE: u16 = 1;
    pub const IFLA_VTI_LINK: u16 = 1;
    pub const IFLA_VTI_IKEY: u16 = 2;
    pub const IFLA_VTI_OKEY: u16 = 3;
    pub const IFLA_VTI_LOCAL: u16 = 4;
    pub const IFLA_VTI_REMOTE: u16 = 5;
    pub const IFLA_VTI_FWMARK: u16 = 6;
    pub const VXCAN_INFO_PEER: u16 = 1;
    pub const IFLA_VXLAN_ID: u16 = 1;
    pub const IFLA_VXLAN_GROUP: u16 = 2;
    pub const IFLA_VXLAN_LINK: u16 = 3;
    pub const IFLA_VXLAN_LOCAL: u16 = 4;
    pub const IFLA_VXLAN_TTL: u16 = 5;
    pub const IFLA_VXLAN_TOS: u16 = 6;
    pub const IFLA_VXLAN_LEARNING: u16 = 7;
    pub const IFLA_VXLAN_AGEING: u16 = 8;
    pub const IFLA_VXLAN_LIMIT: u16 = 9;
    pub const IFLA_VXLAN_PROXY: u16 = 11;
    pub const IFLA_VXLAN_RSC: u16 = 12;
    pub const IFLA_VXLAN_L2MISS: u16 = 13;
    pub const IFLA_VXLAN_L3MISS: u16 = 14;
    pub const IFLA_VXLAN_PORT: u16 = 15;
    pub const IFLA_VXLAN_GROUP6: u16 = 16;
    pub const IFLA_VXLAN_LOCAL6: u16 = 17;
    pub const IFLA_VXLAN_UDP_CSUM: u16 = 18;
    pub const IFLA_VXLAN_UDP_ZERO_CSUM6_TX: u16 = 19;
    pub const IFLA_VXLAN_UDP_ZERO_CSUM6_RX: u16 = 20;
    pub const IFLA_VXLAN_REMCSUM_TX: u16 = 21;
    pub const IFLA_VXLAN_REMCSUM_RX: u16 = 22;
    pub const IFLA_VXLAN_GBP: u16 = 23;
    pub const IFLA_VXLAN_REMCSUM_NOPARTIAL: u16 = 24;
    pub const IFLA_VXLAN_COLLECT_METADATA: u16 = 25;
    pub const IFLA_VXLAN_LABEL: u16 = 26;
    pub const IFLA_VXLAN_GPE: u16 = 27;
    pub const IFLA_VXLAN_TTL_INHERIT: u16 = 28;
    pub const IFLA_VXLAN_DF: u16 = 29;
    pub const VXLAN_DF_UNSET: u8 = 0;
    pub const VXLAN_DF_SET: u8 = 1;
    pub const VXLAN_DF_INHERIT: u8 = 2;
    pub const IFLA_VXLAN_VNIFILTER: u16 = 30;
    pub const IFLA_VXLAN_LOCALBYPASS: u16 = 31;
    pub const IFLA_VXLAN_LABEL_POLICY: u16 = 32;
    pub const IFLA_VXLAN_RESERVED_BITS: u16 = 33;
    pub const IFLA_VXLAN_MC_ROUTE: u16 = 34;
    pub const IFLA_XFRM_LINK: u16 = 1;
    pub const IFLA_XFRM_IF_ID: u16 = 2;
    pub const GRE_CSUM: u16 = 0x8000;
    pub const GRE_ROUTING: u16 = 0x4000;
    pub const GRE_KEY: u16 = 0x2000;
    pub const GRE_SEQ: u16 = 0x1000;
    pub const GRE_STRICT: u16 = 0x0800;
    pub const GRE_REC: u16 = 0x0700;
    pub const GRE_ACK: u16 = 0x0080;
    pub const GRE_FLAGS: u16 = 0x0078;
    pub const GRE_VERSION: u16 = 0x0007;
    pub const ERSPAN_DIR_INGRESS: u8 = 0;
    pub const ERSPAN_DIR_EGRESS: u8 = 1;
    pub const IFLA_GRE_LINK: u16 = 1;
    pub const IFLA_GRE_IFLAGS: u16 = 2;
    pub const IFLA_GRE_OFLAGS: u16 = 3;
    pub const IFLA_GRE_IKEY: u16 = 4;
    pub const IFLA_GRE_OKEY: u16 = 5;
    pub const IFLA_GRE_LOCAL: u16 = 6;
    pub const IFLA_GRE_REMOTE: u16 = 7;
    pub const IFLA_GRE_TTL: u16 = 8;
    pub const IFLA_GRE_TOS: u16 = 9;
    pub const IFLA_GRE_PMTUDISC: u16 = 10;
    pub const IFLA_GRE_ENCAP_LIMIT: u16 = 11;
    pub const IFLA_GRE_FLOWINFO: u16 = 12;
    pub const IFLA_GRE_ENCAP_TYPE: u16 = 14;
    pub const IFLA_GRE_ENCAP_FLAGS: u16 = 15;
    pub const IFLA_GRE_ENCAP_SPORT: u16 = 16;
    pub const IFLA_GRE_ENCAP_DPORT: u16 = 17;
    pub const IFLA_GRE_COLLECT_METADATA: u16 = 18;
    pub const IFLA_GRE_FWMARK: u16 = 20;
    pub const IFLA_GRE_ERSPAN_INDEX: u16 = 21;
    pub const IFLA_GRE_ERSPAN_VER: u16 = 22;
    pub const IFLA_GRE_ERSPAN_DIR: u16 = 23;
    pub const IFLA_GRE_ERSPAN_HWID: u16 = 24;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IFLA_NETKIT_TAILROOM => "IFLA_NETKIT_TAILROOM",
            IFLA_VLAN_ID => "IFLA_VLAN_ID",
            IFLA_VLAN_FLAGS => "IFLA_VLAN_FLAGS",
            IFLA_VLAN_EGRESS_QOS => "IFLA_VLAN_EGRESS_QOS",
            IFLA_VLAN_INGRESS_QOS => "IFLA_VLAN_INGRESS_QOS",
            IFLA_VLAN_PROTOCOL => "IFLA_VLAN_PROTOCOL",
            IFLA_VTI_FWMARK => "IFLA_VTI_FWMARK",
            IFLA_VXLAN_LEARNING => "IFLA_VXLAN_LEARNING",
            IFLA_VXLAN_AGEING => "IFLA_VXLAN_AGEING",
            IFLA_VXLAN_PROXY => "IFLA_VXLAN_PROXY",
            IFLA_VXLAN_RSC => "IFLA_VXLAN_RSC",
            IFLA_VXLAN_L2MISS => "IFLA_VXLAN_L2MISS",
            IFLA_VXLAN_L3MISS => "IFLA_VXLAN_L3MISS",
            IFLA_VXLAN_PORT => "IFLA_VXLAN_PORT",
            IFLA_VXLAN_GROUP6 => "IFLA_VXLAN_GROUP6",
            IFLA_VXLAN_LOCAL6 => "IFLA_VXLAN_LOCAL6",
            IFLA_VXLAN_UDP_CSUM => "IFLA_VXLAN_UDP_CSUM",
            IFLA_VXLAN_UDP_ZERO_CSUM6_TX => "IFLA_VXLAN_UDP_ZERO_CSUM6_TX",
            IFLA_VXLAN_UDP_ZERO_CSUM6_RX => "IFLA_VXLAN_UDP_ZERO_CSUM6_RX",
            IFLA_VXLAN_REMCSUM_TX => "IFLA_VXLAN_REMCSUM_TX",
            IFLA_VXLAN_REMCSUM_RX => "IFLA_VXLAN_REMCSUM_RX",
            IFLA_VXLAN_GBP => "IFLA_VXLAN_GBP",
            IFLA_VXLAN_REMCSUM_NOPARTIAL => "IFLA_VXLAN_REMCSUM_NOPARTIAL",
            IFLA_VXLAN_COLLECT_METADATA => "IFLA_VXLAN_COLLECT_METADATA",
            IFLA_VXLAN_LABEL => "IFLA_VXLAN_LABEL",
            IFLA_VXLAN_GPE => "IFLA_VXLAN_GPE",
            IFLA_VXLAN_TTL_INHERIT => "IFLA_VXLAN_TTL_INHERIT",
            IFLA_VXLAN_DF => "IFLA_VXLAN_DF",
            IFLA_VXLAN_VNIFILTER => "IFLA_VXLAN_VNIFILTER",
            IFLA_VXLAN_LOCALBYPASS => "IFLA_VXLAN_LOCALBYPASS",
            IFLA_VXLAN_LABEL_POLICY => "IFLA_VXLAN_LABEL_POLICY",
            IFLA_VXLAN_RESERVED_BITS => "IFLA_VXLAN_RESERVED_BITS",
            IFLA_VXLAN_MC_ROUTE => "IFLA_VXLAN_MC_ROUTE",
            GRE_CSUM => "GRE_CSUM",
            GRE_ROUTING => "GRE_ROUTING",
            GRE_KEY => "GRE_KEY",
            GRE_SEQ => "GRE_SEQ",
            GRE_STRICT => "GRE_STRICT",
            GRE_REC => "GRE_REC",
            GRE_ACK => "GRE_ACK",
            GRE_FLAGS => "GRE_FLAGS",
            IFLA_GRE_PMTUDISC => "IFLA_GRE_PMTUDISC",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IFLA_NETKIT_TAILROOM => true,
            IFLA_VLAN_ID => true,
            IFLA_VLAN_FLAGS => true,
            IFLA_VLAN_EGRESS_QOS => true,
            IFLA_VLAN_INGRESS_QOS => true,
            IFLA_VLAN_PROTOCOL => true,
            IFLA_VTI_FWMARK => true,
            IFLA_VXLAN_LEARNING => true,
            IFLA_VXLAN_AGEING => true,
            IFLA_VXLAN_PROXY => true,
            IFLA_VXLAN_RSC => true,
            IFLA_VXLAN_L2MISS => true,
            IFLA_VXLAN_L3MISS => true,
            IFLA_VXLAN_PORT => true,
            IFLA_VXLAN_GROUP6 => true,
            IFLA_VXLAN_LOCAL6 => true,
            IFLA_VXLAN_UDP_CSUM => true,
            IFLA_VXLAN_UDP_ZERO_CSUM6_TX => true,
            IFLA_VXLAN_UDP_ZERO_CSUM6_RX => true,
            IFLA_VXLAN_REMCSUM_TX => true,
            IFLA_VXLAN_REMCSUM_RX => true,
            IFLA_VXLAN_GBP => true,
            IFLA_VXLAN_REMCSUM_NOPARTIAL => true,
            IFLA_VXLAN_COLLECT_METADATA => true,
            IFLA_VXLAN_LABEL => true,
            IFLA_VXLAN_GPE => true,
            IFLA_VXLAN_TTL_INHERIT => true,
            IFLA_VXLAN_DF => true,
            IFLA_VXLAN_VNIFILTER => true,
            IFLA_VXLAN_LOCALBYPASS => true,
            IFLA_VXLAN_LABEL_POLICY => true,
            IFLA_VXLAN_RESERVED_BITS => true,
            IFLA_VXLAN_MC_ROUTE => true,
            GRE_CSUM => true,
            GRE_ROUTING => true,
            GRE_KEY => true,
            GRE_SEQ => true,
            GRE_STRICT => true,
            GRE_REC => true,
            GRE_ACK => true,
            GRE_FLAGS => true,
            IFLA_GRE_PMTUDISC => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 96;
    }
};

/// Typed RTNetlink NLA codec for TunnelInfoCodecC attributes.
pub struct TunnelInfoCodecC {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TunnelInfoCodecC {
        return .{ .allocator = allocator, .items = .{} };
    }

    pub fn deinit(*_) {
        freeRawNlas(_.allocator, &_.items);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn find(kind: u16): RawRouteNla? {
        return findRawNla(_.items.items, kind);
    }

    pub fn has(kind: u16): bool {
        return findRawNla(_.items.items, kind) != null;
    }

    pub fn setRaw(*_, kind: u16, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].kind == kind) {
                const dup = try unsafe { _.allocator.dupe(u8, value) };
                unsafe { _.allocator.free(_.items.items[i].value); }
                _.items.items[i].value = dup;
                return;
            }
            i += 1;
        }
        try _.items.append(_.allocator, try RawRouteNla.init(_.allocator, kind, value));
    }

    pub fn setU8(*_, kind: u16, val: u8): void! {
        const b: [1]u8 = [val];
        try _.setRaw(kind, &b);
    }

    pub fn setU16(*_, kind: u16, val: u16): void! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU32(*_, kind: u16, val: u32): void! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setU64(*_, kind: u16, val: u64): void! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, val, .little);
        try _.setRaw(kind, &b);
    }

    pub fn setString(*_, kind: u16, text: []const u8): void! {
        let tmp = try unsafe { _.allocator.alloc(u8, text.len + 1) };
        defer { unsafe { _.allocator.free(tmp); } }
        @memcpy(tmp[0..text.len], text);
        tmp[text.len] = 0;
        try _.setRaw(kind, tmp);
    }

    pub fn getU8(kind: u16): u8? {
        const item = _.find(kind) orelse return null;
        if (item.value.len < 1) return null;
        return item.value[0];
    }

    pub fn getU16(kind: u16): u16? {
        const item = _.find(kind) orelse return null;
        return readU16LeSafe(item.value) catch null;
    }

    pub fn getU32(kind: u16): u32? {
        const item = _.find(kind) orelse return null;
        return readU32LeSafe(item.value) catch null;
    }

    pub fn getU64(kind: u16): u64? {
        const item = _.find(kind) orelse return null;
        return readU64LeSafe(item.value) catch null;
    }

    pub fn getString(kind: u16): ([]const u8)? {
        const item = _.find(kind) orelse return null;
        return readCStringSafe(item.value);
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            try _.items.items[i].emit(buf);
            i += 1;
        }
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TunnelInfoCodecC! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaNetkitTailroom(): bool {
        return _.has(TunnelConstsC.IFLA_NETKIT_TAILROOM);
    }

    pub fn getIflaNetkitTailroom(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_NETKIT_TAILROOM) orelse return null;
        return item.value;
    }

    pub fn setIflaNetkitTailroom(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_NETKIT_TAILROOM, val);
    }

    pub fn hasIflaVlanId(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_ID);
    }

    pub fn getIflaVlanId(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanId(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_ID, val);
    }

    pub fn hasIflaVlanFlags(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_FLAGS);
    }

    pub fn getIflaVlanFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_FLAGS, val);
    }

    pub fn hasIflaVlanEgressQos(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_EGRESS_QOS);
    }

    pub fn getIflaVlanEgressQos(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_EGRESS_QOS) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanEgressQos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_EGRESS_QOS, val);
    }

    pub fn hasIflaVlanIngressQos(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_INGRESS_QOS);
    }

    pub fn getIflaVlanIngressQos(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_INGRESS_QOS) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanIngressQos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_INGRESS_QOS, val);
    }

    pub fn hasIflaVlanProtocol(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_PROTOCOL);
    }

    pub fn getIflaVlanProtocol(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_PROTOCOL) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanProtocol(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_PROTOCOL, val);
    }

    pub fn hasIflaVlanQosMapping(): bool {
        return _.has(TunnelConstsC.IFLA_VLAN_QOS_MAPPING);
    }

    pub fn getIflaVlanQosMapping(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VLAN_QOS_MAPPING) orelse return null;
        return item.value;
    }

    pub fn setIflaVlanQosMapping(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VLAN_QOS_MAPPING, val);
    }

    pub fn hasIflaVrfTable(): bool {
        return _.has(TunnelConstsC.IFLA_VRF_TABLE);
    }

    pub fn getIflaVrfTable(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VRF_TABLE) orelse return null;
        return item.value;
    }

    pub fn setIflaVrfTable(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VRF_TABLE, val);
    }

    pub fn hasIflaVtiLink(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_LINK);
    }

    pub fn getIflaVtiLink(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiLink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_LINK, val);
    }

    pub fn hasIflaVtiIkey(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_IKEY);
    }

    pub fn getIflaVtiIkey(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_IKEY) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiIkey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_IKEY, val);
    }

    pub fn hasIflaVtiOkey(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_OKEY);
    }

    pub fn getIflaVtiOkey(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_OKEY) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiOkey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_OKEY, val);
    }

    pub fn hasIflaVtiLocal(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_LOCAL);
    }

    pub fn getIflaVtiLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_LOCAL, val);
    }

    pub fn hasIflaVtiRemote(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_REMOTE);
    }

    pub fn getIflaVtiRemote(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_REMOTE) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiRemote(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_REMOTE, val);
    }

    pub fn hasIflaVtiFwmark(): bool {
        return _.has(TunnelConstsC.IFLA_VTI_FWMARK);
    }

    pub fn getIflaVtiFwmark(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VTI_FWMARK) orelse return null;
        return item.value;
    }

    pub fn setIflaVtiFwmark(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VTI_FWMARK, val);
    }

    pub fn hasVxcanInfoPeer(): bool {
        return _.has(TunnelConstsC.VXCAN_INFO_PEER);
    }

    pub fn getVxcanInfoPeer(): ([]const u8)? {
        const item = _.find(TunnelConstsC.VXCAN_INFO_PEER) orelse return null;
        return item.value;
    }

    pub fn setVxcanInfoPeer(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.VXCAN_INFO_PEER, val);
    }

    pub fn hasIflaVxlanId(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_ID);
    }

    pub fn getIflaVxlanId(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanId(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_ID, val);
    }

    pub fn hasIflaVxlanGroup(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_GROUP);
    }

    pub fn getIflaVxlanGroup(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_GROUP) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanGroup(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_GROUP, val);
    }

    pub fn hasIflaVxlanLink(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LINK);
    }

    pub fn getIflaVxlanLink(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LINK, val);
    }

    pub fn hasIflaVxlanLocal(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LOCAL);
    }

    pub fn getIflaVxlanLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LOCAL, val);
    }

    pub fn hasIflaVxlanTtl(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_TTL);
    }

    pub fn getIflaVxlanTtl(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_TTL) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanTtl(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_TTL, val);
    }

    pub fn hasIflaVxlanTos(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_TOS);
    }

    pub fn getIflaVxlanTos(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_TOS) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanTos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_TOS, val);
    }

    pub fn hasIflaVxlanLearning(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LEARNING);
    }

    pub fn getIflaVxlanLearning(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LEARNING) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLearning(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LEARNING, val);
    }

    pub fn hasIflaVxlanAgeing(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_AGEING);
    }

    pub fn getIflaVxlanAgeing(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_AGEING) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanAgeing(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_AGEING, val);
    }

    pub fn hasIflaVxlanLimit(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LIMIT);
    }

    pub fn getIflaVxlanLimit(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLimit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LIMIT, val);
    }

    pub fn hasIflaVxlanProxy(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_PROXY);
    }

    pub fn getIflaVxlanProxy(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_PROXY) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanProxy(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_PROXY, val);
    }

    pub fn hasIflaVxlanRsc(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_RSC);
    }

    pub fn getIflaVxlanRsc(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_RSC) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanRsc(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_RSC, val);
    }

    pub fn hasIflaVxlanL2miss(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_L2MISS);
    }

    pub fn getIflaVxlanL2miss(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_L2MISS) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanL2miss(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_L2MISS, val);
    }

    pub fn hasIflaVxlanL3miss(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_L3MISS);
    }

    pub fn getIflaVxlanL3miss(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_L3MISS) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanL3miss(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_L3MISS, val);
    }

    pub fn hasIflaVxlanPort(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_PORT);
    }

    pub fn getIflaVxlanPort(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanPort(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_PORT, val);
    }

    pub fn hasIflaVxlanGroup6(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_GROUP6);
    }

    pub fn getIflaVxlanGroup6(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_GROUP6) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanGroup6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_GROUP6, val);
    }

    pub fn hasIflaVxlanLocal6(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LOCAL6);
    }

    pub fn getIflaVxlanLocal6(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LOCAL6) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLocal6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LOCAL6, val);
    }

    pub fn hasIflaVxlanUdpCsum(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_UDP_CSUM);
    }

    pub fn getIflaVxlanUdpCsum(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_UDP_CSUM) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanUdpCsum(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_UDP_CSUM, val);
    }

    pub fn hasIflaVxlanUdpZeroCsum6Tx(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_TX);
    }

    pub fn getIflaVxlanUdpZeroCsum6Tx(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_TX) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanUdpZeroCsum6Tx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_TX, val);
    }

    pub fn hasIflaVxlanUdpZeroCsum6Rx(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_RX);
    }

    pub fn getIflaVxlanUdpZeroCsum6Rx(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_RX) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanUdpZeroCsum6Rx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_UDP_ZERO_CSUM6_RX, val);
    }

    pub fn hasIflaVxlanRemcsumTx(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_REMCSUM_TX);
    }

    pub fn getIflaVxlanRemcsumTx(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_REMCSUM_TX) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanRemcsumTx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_REMCSUM_TX, val);
    }

    pub fn hasIflaVxlanRemcsumRx(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_REMCSUM_RX);
    }

    pub fn getIflaVxlanRemcsumRx(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_REMCSUM_RX) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanRemcsumRx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_REMCSUM_RX, val);
    }

    pub fn hasIflaVxlanGbp(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_GBP);
    }

    pub fn getIflaVxlanGbp(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_GBP) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanGbp(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_GBP, val);
    }

    pub fn hasIflaVxlanRemcsumNopartial(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_REMCSUM_NOPARTIAL);
    }

    pub fn getIflaVxlanRemcsumNopartial(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_REMCSUM_NOPARTIAL) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanRemcsumNopartial(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_REMCSUM_NOPARTIAL, val);
    }

    pub fn hasIflaVxlanCollectMetadata(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_COLLECT_METADATA);
    }

    pub fn getIflaVxlanCollectMetadata(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_COLLECT_METADATA) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanCollectMetadata(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_COLLECT_METADATA, val);
    }

    pub fn hasIflaVxlanLabel(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LABEL);
    }

    pub fn getIflaVxlanLabel(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LABEL) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLabel(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LABEL, val);
    }

    pub fn hasIflaVxlanGpe(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_GPE);
    }

    pub fn getIflaVxlanGpe(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_GPE) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanGpe(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_GPE, val);
    }

    pub fn hasIflaVxlanTtlInherit(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_TTL_INHERIT);
    }

    pub fn getIflaVxlanTtlInherit(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_TTL_INHERIT) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanTtlInherit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_TTL_INHERIT, val);
    }

    pub fn hasIflaVxlanDf(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_DF);
    }

    pub fn getIflaVxlanDf(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_DF) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanDf(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_DF, val);
    }

    pub fn hasIflaVxlanVnifilter(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_VNIFILTER);
    }

    pub fn getIflaVxlanVnifilter(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_VNIFILTER) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanVnifilter(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_VNIFILTER, val);
    }

    pub fn hasIflaVxlanLocalbypass(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LOCALBYPASS);
    }

    pub fn getIflaVxlanLocalbypass(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LOCALBYPASS) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLocalbypass(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LOCALBYPASS, val);
    }

    pub fn hasIflaVxlanLabelPolicy(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_LABEL_POLICY);
    }

    pub fn getIflaVxlanLabelPolicy(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_LABEL_POLICY) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanLabelPolicy(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_LABEL_POLICY, val);
    }

    pub fn hasIflaVxlanReservedBits(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_RESERVED_BITS);
    }

    pub fn getIflaVxlanReservedBits(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_RESERVED_BITS) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanReservedBits(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_RESERVED_BITS, val);
    }

    pub fn hasIflaVxlanMcRoute(): bool {
        return _.has(TunnelConstsC.IFLA_VXLAN_MC_ROUTE);
    }

    pub fn getIflaVxlanMcRoute(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_VXLAN_MC_ROUTE) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanMcRoute(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_VXLAN_MC_ROUTE, val);
    }

    pub fn hasIflaXfrmLink(): bool {
        return _.has(TunnelConstsC.IFLA_XFRM_LINK);
    }

    pub fn getIflaXfrmLink(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_XFRM_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaXfrmLink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_XFRM_LINK, val);
    }

    pub fn hasIflaXfrmIfId(): bool {
        return _.has(TunnelConstsC.IFLA_XFRM_IF_ID);
    }

    pub fn getIflaXfrmIfId(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_XFRM_IF_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaXfrmIfId(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_XFRM_IF_ID, val);
    }

    pub fn hasGreCsum(): bool {
        return _.has(TunnelConstsC.GRE_CSUM);
    }

    pub fn getGreCsum(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_CSUM) orelse return null;
        return item.value;
    }

    pub fn setGreCsum(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_CSUM, val);
    }

    pub fn hasGreRouting(): bool {
        return _.has(TunnelConstsC.GRE_ROUTING);
    }

    pub fn getGreRouting(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_ROUTING) orelse return null;
        return item.value;
    }

    pub fn setGreRouting(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_ROUTING, val);
    }

    pub fn hasGreKey(): bool {
        return _.has(TunnelConstsC.GRE_KEY);
    }

    pub fn getGreKey(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_KEY) orelse return null;
        return item.value;
    }

    pub fn setGreKey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_KEY, val);
    }

    pub fn hasGreSeq(): bool {
        return _.has(TunnelConstsC.GRE_SEQ);
    }

    pub fn getGreSeq(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_SEQ) orelse return null;
        return item.value;
    }

    pub fn setGreSeq(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_SEQ, val);
    }

    pub fn hasGreStrict(): bool {
        return _.has(TunnelConstsC.GRE_STRICT);
    }

    pub fn getGreStrict(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_STRICT) orelse return null;
        return item.value;
    }

    pub fn setGreStrict(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_STRICT, val);
    }

    pub fn hasGreRec(): bool {
        return _.has(TunnelConstsC.GRE_REC);
    }

    pub fn getGreRec(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_REC) orelse return null;
        return item.value;
    }

    pub fn setGreRec(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_REC, val);
    }

    pub fn hasGreAck(): bool {
        return _.has(TunnelConstsC.GRE_ACK);
    }

    pub fn getGreAck(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_ACK) orelse return null;
        return item.value;
    }

    pub fn setGreAck(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_ACK, val);
    }

    pub fn hasGreFlags(): bool {
        return _.has(TunnelConstsC.GRE_FLAGS);
    }

    pub fn getGreFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setGreFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_FLAGS, val);
    }

    pub fn hasGreVersion(): bool {
        return _.has(TunnelConstsC.GRE_VERSION);
    }

    pub fn getGreVersion(): ([]const u8)? {
        const item = _.find(TunnelConstsC.GRE_VERSION) orelse return null;
        return item.value;
    }

    pub fn setGreVersion(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.GRE_VERSION, val);
    }

    pub fn hasIflaGreLink(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_LINK);
    }

    pub fn getIflaGreLink(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_LINK) orelse return null;
        return item.value;
    }

    pub fn setIflaGreLink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_LINK, val);
    }

    pub fn hasIflaGreIflags(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_IFLAGS);
    }

    pub fn getIflaGreIflags(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_IFLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaGreIflags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_IFLAGS, val);
    }

    pub fn hasIflaGreOflags(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_OFLAGS);
    }

    pub fn getIflaGreOflags(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_OFLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaGreOflags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_OFLAGS, val);
    }

    pub fn hasIflaGreIkey(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_IKEY);
    }

    pub fn getIflaGreIkey(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_IKEY) orelse return null;
        return item.value;
    }

    pub fn setIflaGreIkey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_IKEY, val);
    }

    pub fn hasIflaGreOkey(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_OKEY);
    }

    pub fn getIflaGreOkey(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_OKEY) orelse return null;
        return item.value;
    }

    pub fn setIflaGreOkey(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_OKEY, val);
    }

    pub fn hasIflaGreLocal(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_LOCAL);
    }

    pub fn getIflaGreLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaGreLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_LOCAL, val);
    }

    pub fn hasIflaGreRemote(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_REMOTE);
    }

    pub fn getIflaGreRemote(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_REMOTE) orelse return null;
        return item.value;
    }

    pub fn setIflaGreRemote(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_REMOTE, val);
    }

    pub fn hasIflaGreTtl(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_TTL);
    }

    pub fn getIflaGreTtl(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_TTL) orelse return null;
        return item.value;
    }

    pub fn setIflaGreTtl(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_TTL, val);
    }

    pub fn hasIflaGreTos(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_TOS);
    }

    pub fn getIflaGreTos(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_TOS) orelse return null;
        return item.value;
    }

    pub fn setIflaGreTos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_TOS, val);
    }

    pub fn hasIflaGrePmtudisc(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_PMTUDISC);
    }

    pub fn getIflaGrePmtudisc(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_PMTUDISC) orelse return null;
        return item.value;
    }

    pub fn setIflaGrePmtudisc(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_PMTUDISC, val);
    }

    pub fn hasIflaGreEncapLimit(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ENCAP_LIMIT);
    }

    pub fn getIflaGreEncapLimit(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ENCAP_LIMIT) orelse return null;
        return item.value;
    }

    pub fn setIflaGreEncapLimit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ENCAP_LIMIT, val);
    }

    pub fn hasIflaGreFlowinfo(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_FLOWINFO);
    }

    pub fn getIflaGreFlowinfo(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_FLOWINFO) orelse return null;
        return item.value;
    }

    pub fn setIflaGreFlowinfo(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_FLOWINFO, val);
    }

    pub fn hasIflaGreEncapType(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ENCAP_TYPE);
    }

    pub fn getIflaGreEncapType(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ENCAP_TYPE) orelse return null;
        return item.value;
    }

    pub fn setIflaGreEncapType(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ENCAP_TYPE, val);
    }

    pub fn hasIflaGreEncapFlags(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ENCAP_FLAGS);
    }

    pub fn getIflaGreEncapFlags(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ENCAP_FLAGS) orelse return null;
        return item.value;
    }

    pub fn setIflaGreEncapFlags(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ENCAP_FLAGS, val);
    }

    pub fn hasIflaGreEncapSport(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ENCAP_SPORT);
    }

    pub fn getIflaGreEncapSport(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ENCAP_SPORT) orelse return null;
        return item.value;
    }

    pub fn setIflaGreEncapSport(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ENCAP_SPORT, val);
    }

    pub fn hasIflaGreEncapDport(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ENCAP_DPORT);
    }

    pub fn getIflaGreEncapDport(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ENCAP_DPORT) orelse return null;
        return item.value;
    }

    pub fn setIflaGreEncapDport(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ENCAP_DPORT, val);
    }

    pub fn hasIflaGreCollectMetadata(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_COLLECT_METADATA);
    }

    pub fn getIflaGreCollectMetadata(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_COLLECT_METADATA) orelse return null;
        return item.value;
    }

    pub fn setIflaGreCollectMetadata(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_COLLECT_METADATA, val);
    }

    pub fn hasIflaGreFwmark(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_FWMARK);
    }

    pub fn getIflaGreFwmark(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_FWMARK) orelse return null;
        return item.value;
    }

    pub fn setIflaGreFwmark(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_FWMARK, val);
    }

    pub fn hasIflaGreErspanIndex(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ERSPAN_INDEX);
    }

    pub fn getIflaGreErspanIndex(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ERSPAN_INDEX) orelse return null;
        return item.value;
    }

    pub fn setIflaGreErspanIndex(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ERSPAN_INDEX, val);
    }

    pub fn hasIflaGreErspanVer(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ERSPAN_VER);
    }

    pub fn getIflaGreErspanVer(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ERSPAN_VER) orelse return null;
        return item.value;
    }

    pub fn setIflaGreErspanVer(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ERSPAN_VER, val);
    }

    pub fn hasIflaGreErspanDir(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ERSPAN_DIR);
    }

    pub fn getIflaGreErspanDir(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ERSPAN_DIR) orelse return null;
        return item.value;
    }

    pub fn setIflaGreErspanDir(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ERSPAN_DIR, val);
    }

    pub fn hasIflaGreErspanHwid(): bool {
        return _.has(TunnelConstsC.IFLA_GRE_ERSPAN_HWID);
    }

    pub fn getIflaGreErspanHwid(): ([]const u8)? {
        const item = _.find(TunnelConstsC.IFLA_GRE_ERSPAN_HWID) orelse return null;
        return item.value;
    }

    pub fn setIflaGreErspanHwid(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsC.IFLA_GRE_ERSPAN_HWID, val);
    }
}
