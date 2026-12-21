// RTNetlink SR-IOV Virtual Function (VF) constants and codec.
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

pub const VfConsts = struct {
    pub const IFLA_NUM_VF: u16 = 21;
    pub const IFLA_VFINFO_LIST: u16 = 22;
    pub const IFLA_VF_PORTS: u16 = 24;
    pub const IFLA_PORT_SELF: u16 = 25;
    pub const IFLA_PHYS_PORT_ID: u16 = 34;
    pub const IFLA_PHYS_PORT_NAME: u16 = 38;
    pub const DEVLINK_ATTR_PORT_INDEX: u16 = 3;
    pub const RTEXT_FILTER_VF: u32 = 1 << 0;
    pub const IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL: u16 = 27;
    pub const IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL: u16 = 28;
    pub const IFLA_BAREUDP_SRCPORT_MIN: u16 = 3;
    pub const IFLA_INFO_PORT_KIND: u16 = 4;
    pub const IFLA_INFO_PORT_DATA: u16 = 5;
    pub const IFLA_VXLAN_PORT_RANGE: u16 = 10;
    pub const VF_INFO_BROADCAST_LEN: usize = 32;
    pub const VF_INFO_GUID_LEN: usize = 12;
    pub const VF_INFO_LINK_STATE_LEN: usize = 8;
    pub const IFLA_VF_LINK_STATE_AUTO: u32 = 0;
    pub const IFLA_VF_LINK_STATE_ENABLE: u32 = 1;
    pub const IFLA_VF_LINK_STATE_DISABLE: u32 = 2;
    pub const VF_INFO_RATE_LEN: usize = 12;
    pub const VF_INFO_RSS_QUERY_EN_LEN: usize = 8;
    pub const VF_INFO_SPOOFCHK_LEN: usize = 8;
    pub const IFLA_VF_STATS_RX_PACKETS: u16 = 0;
    pub const IFLA_VF_STATS_TX_PACKETS: u16 = 1;
    pub const IFLA_VF_STATS_RX_BYTES: u16 = 2;
    pub const IFLA_VF_STATS_TX_BYTES: u16 = 3;
    pub const IFLA_VF_STATS_BROADCAST: u16 = 4;
    pub const IFLA_VF_STATS_MULTICAST: u16 = 5;
    pub const IFLA_VF_STATS_RX_DROPPED: u16 = 7;
    pub const IFLA_VF_STATS_TX_DROPPED: u16 = 8;
    pub const VF_INFO_TRUST_LEN: usize = 8;
    pub const VF_INFO_TX_RATE_LEN: usize = 8;
    pub const IFLA_VF_INFO: u16 = 1;
    pub const IFLA_VF_MAC: u16 = 1;
    pub const IFLA_VF_VLAN: u16 = 2;
    pub const IFLA_VF_TX_RATE: u16 = 3;
    pub const IFLA_VF_SPOOFCHK: u16 = 4;
    pub const IFLA_VF_LINK_STATE: u16 = 5;
    pub const IFLA_VF_RATE: u16 = 6;
    pub const IFLA_VF_RSS_QUERY_EN: u16 = 7;
    pub const IFLA_VF_STATS: u16 = 8;
    pub const IFLA_VF_TRUST: u16 = 9;
    pub const IFLA_VF_IB_NODE_GUID: u16 = 10;
    pub const IFLA_VF_IB_PORT_GUID: u16 = 11;
    pub const IFLA_VF_VLAN_LIST: u16 = 12;
    pub const IFLA_VF_BROADCAST: u16 = 13;
    pub const IFLA_VF_PORT: u16 = 1;
    pub const IFLA_PORT_VF: u16 = 1;
    pub const IFLA_PORT_PROFILE: u16 = 2;
    pub const IFLA_PORT_INSTANCE_UUID: u16 = 4;
    pub const IFLA_PORT_HOST_UUID: u16 = 5;
    pub const IFLA_PORT_REQUEST: u16 = 6;
    pub const IFLA_PORT_RESPONSE: u16 = 7;
    pub const IFLA_VF_VLAN_INFO: u16 = 1;
    pub const VF_VLAN_INFO_LEN: usize = 16;
    pub const VF_INFO_VLAN_LEN: usize = 12;

    pub fn nameOf(val: u16): []const u8 {
        return switch (val) {
            IFLA_NUM_VF => "IFLA_NUM_VF",
            IFLA_VFINFO_LIST => "IFLA_VFINFO_LIST",
            IFLA_VF_PORTS => "IFLA_VF_PORTS",
            IFLA_PORT_SELF => "IFLA_PORT_SELF",
            IFLA_PHYS_PORT_ID => "IFLA_PHYS_PORT_ID",
            IFLA_PHYS_PORT_NAME => "IFLA_PHYS_PORT_NAME",
            DEVLINK_ATTR_PORT_INDEX => "DEVLINK_ATTR_PORT_INDEX",
            IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL => "IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL",
            IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL => "IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL",
            IFLA_INFO_PORT_KIND => "IFLA_INFO_PORT_KIND",
            IFLA_INFO_PORT_DATA => "IFLA_INFO_PORT_DATA",
            IFLA_VXLAN_PORT_RANGE => "IFLA_VXLAN_PORT_RANGE",
            IFLA_VF_STATS_RX_PACKETS => "IFLA_VF_STATS_RX_PACKETS",
            IFLA_VF_STATS_TX_PACKETS => "IFLA_VF_STATS_TX_PACKETS",
            IFLA_VF_STATS_RX_BYTES => "IFLA_VF_STATS_RX_BYTES",
            IFLA_VF_STATS_RX_DROPPED => "IFLA_VF_STATS_RX_DROPPED",
            IFLA_VF_STATS_TX_DROPPED => "IFLA_VF_STATS_TX_DROPPED",
            IFLA_VF_RATE => "IFLA_VF_RATE",
            IFLA_VF_TRUST => "IFLA_VF_TRUST",
            IFLA_VF_IB_PORT_GUID => "IFLA_VF_IB_PORT_GUID",
            IFLA_VF_VLAN_LIST => "IFLA_VF_VLAN_LIST",
            IFLA_VF_BROADCAST => "IFLA_VF_BROADCAST",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u16): bool {
        return switch (val) {
            IFLA_NUM_VF => true,
            IFLA_VFINFO_LIST => true,
            IFLA_VF_PORTS => true,
            IFLA_PORT_SELF => true,
            IFLA_PHYS_PORT_ID => true,
            IFLA_PHYS_PORT_NAME => true,
            DEVLINK_ATTR_PORT_INDEX => true,
            IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL => true,
            IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL => true,
            IFLA_INFO_PORT_KIND => true,
            IFLA_INFO_PORT_DATA => true,
            IFLA_VXLAN_PORT_RANGE => true,
            IFLA_VF_STATS_RX_PACKETS => true,
            IFLA_VF_STATS_TX_PACKETS => true,
            IFLA_VF_STATS_RX_BYTES => true,
            IFLA_VF_STATS_RX_DROPPED => true,
            IFLA_VF_STATS_TX_DROPPED => true,
            IFLA_VF_RATE => true,
            IFLA_VF_TRUST => true,
            IFLA_VF_IB_PORT_GUID => true,
            IFLA_VF_VLAN_LIST => true,
            IFLA_VF_BROADCAST => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 57;
    }
};

/// Typed RTNetlink NLA codec for VfInfoCodec attributes.
pub struct VfInfoCodec {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): VfInfoCodec {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): VfInfoCodec! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasIflaNumVf(): bool {
        return _.has(VfConsts.IFLA_NUM_VF);
    }

    pub fn getIflaNumVf(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_NUM_VF) orelse return null;
        return item.value;
    }

    pub fn setIflaNumVf(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_NUM_VF, val);
    }

    pub fn hasIflaVfinfoList(): bool {
        return _.has(VfConsts.IFLA_VFINFO_LIST);
    }

    pub fn getIflaVfinfoList(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VFINFO_LIST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfinfoList(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VFINFO_LIST, val);
    }

    pub fn hasIflaVfPorts(): bool {
        return _.has(VfConsts.IFLA_VF_PORTS);
    }

    pub fn getIflaVfPorts(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_PORTS) orelse return null;
        return item.value;
    }

    pub fn setIflaVfPorts(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_PORTS, val);
    }

    pub fn hasIflaPortSelf(): bool {
        return _.has(VfConsts.IFLA_PORT_SELF);
    }

    pub fn getIflaPortSelf(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_SELF) orelse return null;
        return item.value;
    }

    pub fn setIflaPortSelf(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_SELF, val);
    }

    pub fn hasIflaPhysPortId(): bool {
        return _.has(VfConsts.IFLA_PHYS_PORT_ID);
    }

    pub fn getIflaPhysPortId(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PHYS_PORT_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaPhysPortId(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PHYS_PORT_ID, val);
    }

    pub fn hasIflaPhysPortName(): bool {
        return _.has(VfConsts.IFLA_PHYS_PORT_NAME);
    }

    pub fn getIflaPhysPortName(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PHYS_PORT_NAME) orelse return null;
        return item.value;
    }

    pub fn setIflaPhysPortName(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PHYS_PORT_NAME, val);
    }

    pub fn hasDevlinkAttrPortIndex(): bool {
        return _.has(VfConsts.DEVLINK_ATTR_PORT_INDEX);
    }

    pub fn getDevlinkAttrPortIndex(): ([]const u8)? {
        const item = _.find(VfConsts.DEVLINK_ATTR_PORT_INDEX) orelse return null;
        return item.value;
    }

    pub fn setDevlinkAttrPortIndex(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.DEVLINK_ATTR_PORT_INDEX, val);
    }

    pub fn hasIpv4DevconfIgmpv2UnsolicitedReportInterval(): bool {
        return _.has(VfConsts.IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL);
    }

    pub fn getIpv4DevconfIgmpv2UnsolicitedReportInterval(): ([]const u8)? {
        const item = _.find(VfConsts.IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfIgmpv2UnsolicitedReportInterval(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IPV4_DEVCONF_IGMPV2_UNSOLICITED_REPORT_INTERVAL, val);
    }

    pub fn hasIpv4DevconfIgmpv3UnsolicitedReportInterval(): bool {
        return _.has(VfConsts.IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL);
    }

    pub fn getIpv4DevconfIgmpv3UnsolicitedReportInterval(): ([]const u8)? {
        const item = _.find(VfConsts.IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfIgmpv3UnsolicitedReportInterval(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IPV4_DEVCONF_IGMPV3_UNSOLICITED_REPORT_INTERVAL, val);
    }

    pub fn hasIflaBareudpSrcportMin(): bool {
        return _.has(VfConsts.IFLA_BAREUDP_SRCPORT_MIN);
    }

    pub fn getIflaBareudpSrcportMin(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_BAREUDP_SRCPORT_MIN) orelse return null;
        return item.value;
    }

    pub fn setIflaBareudpSrcportMin(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_BAREUDP_SRCPORT_MIN, val);
    }

    pub fn hasIflaInfoPortKind(): bool {
        return _.has(VfConsts.IFLA_INFO_PORT_KIND);
    }

    pub fn getIflaInfoPortKind(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_INFO_PORT_KIND) orelse return null;
        return item.value;
    }

    pub fn setIflaInfoPortKind(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_INFO_PORT_KIND, val);
    }

    pub fn hasIflaInfoPortData(): bool {
        return _.has(VfConsts.IFLA_INFO_PORT_DATA);
    }

    pub fn getIflaInfoPortData(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_INFO_PORT_DATA) orelse return null;
        return item.value;
    }

    pub fn setIflaInfoPortData(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_INFO_PORT_DATA, val);
    }

    pub fn hasIflaVxlanPortRange(): bool {
        return _.has(VfConsts.IFLA_VXLAN_PORT_RANGE);
    }

    pub fn getIflaVxlanPortRange(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VXLAN_PORT_RANGE) orelse return null;
        return item.value;
    }

    pub fn setIflaVxlanPortRange(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VXLAN_PORT_RANGE, val);
    }

    pub fn hasIflaVfStatsRxPackets(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_RX_PACKETS);
    }

    pub fn getIflaVfStatsRxPackets(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_RX_PACKETS) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsRxPackets(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_RX_PACKETS, val);
    }

    pub fn hasIflaVfStatsTxPackets(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_TX_PACKETS);
    }

    pub fn getIflaVfStatsTxPackets(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_TX_PACKETS) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsTxPackets(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_TX_PACKETS, val);
    }

    pub fn hasIflaVfStatsRxBytes(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_RX_BYTES);
    }

    pub fn getIflaVfStatsRxBytes(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_RX_BYTES) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsRxBytes(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_RX_BYTES, val);
    }

    pub fn hasIflaVfStatsTxBytes(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_TX_BYTES);
    }

    pub fn getIflaVfStatsTxBytes(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_TX_BYTES) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsTxBytes(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_TX_BYTES, val);
    }

    pub fn hasIflaVfStatsBroadcast(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_BROADCAST);
    }

    pub fn getIflaVfStatsBroadcast(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_BROADCAST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsBroadcast(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_BROADCAST, val);
    }

    pub fn hasIflaVfStatsMulticast(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_MULTICAST);
    }

    pub fn getIflaVfStatsMulticast(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_MULTICAST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsMulticast(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_MULTICAST, val);
    }

    pub fn hasIflaVfStatsRxDropped(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_RX_DROPPED);
    }

    pub fn getIflaVfStatsRxDropped(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_RX_DROPPED) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsRxDropped(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_RX_DROPPED, val);
    }

    pub fn hasIflaVfStatsTxDropped(): bool {
        return _.has(VfConsts.IFLA_VF_STATS_TX_DROPPED);
    }

    pub fn getIflaVfStatsTxDropped(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS_TX_DROPPED) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStatsTxDropped(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS_TX_DROPPED, val);
    }

    pub fn hasIflaVfInfo(): bool {
        return _.has(VfConsts.IFLA_VF_INFO);
    }

    pub fn getIflaVfInfo(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaVfInfo(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_INFO, val);
    }

    pub fn hasIflaVfMac(): bool {
        return _.has(VfConsts.IFLA_VF_MAC);
    }

    pub fn getIflaVfMac(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_MAC) orelse return null;
        return item.value;
    }

    pub fn setIflaVfMac(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_MAC, val);
    }

    pub fn hasIflaVfVlan(): bool {
        return _.has(VfConsts.IFLA_VF_VLAN);
    }

    pub fn getIflaVfVlan(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_VLAN) orelse return null;
        return item.value;
    }

    pub fn setIflaVfVlan(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_VLAN, val);
    }

    pub fn hasIflaVfTxRate(): bool {
        return _.has(VfConsts.IFLA_VF_TX_RATE);
    }

    pub fn getIflaVfTxRate(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_TX_RATE) orelse return null;
        return item.value;
    }

    pub fn setIflaVfTxRate(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_TX_RATE, val);
    }

    pub fn hasIflaVfSpoofchk(): bool {
        return _.has(VfConsts.IFLA_VF_SPOOFCHK);
    }

    pub fn getIflaVfSpoofchk(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_SPOOFCHK) orelse return null;
        return item.value;
    }

    pub fn setIflaVfSpoofchk(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_SPOOFCHK, val);
    }

    pub fn hasIflaVfLinkState(): bool {
        return _.has(VfConsts.IFLA_VF_LINK_STATE);
    }

    pub fn getIflaVfLinkState(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_LINK_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaVfLinkState(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_LINK_STATE, val);
    }

    pub fn hasIflaVfRate(): bool {
        return _.has(VfConsts.IFLA_VF_RATE);
    }

    pub fn getIflaVfRate(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_RATE) orelse return null;
        return item.value;
    }

    pub fn setIflaVfRate(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_RATE, val);
    }

    pub fn hasIflaVfRssQueryEn(): bool {
        return _.has(VfConsts.IFLA_VF_RSS_QUERY_EN);
    }

    pub fn getIflaVfRssQueryEn(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_RSS_QUERY_EN) orelse return null;
        return item.value;
    }

    pub fn setIflaVfRssQueryEn(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_RSS_QUERY_EN, val);
    }

    pub fn hasIflaVfStats(): bool {
        return _.has(VfConsts.IFLA_VF_STATS);
    }

    pub fn getIflaVfStats(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_STATS) orelse return null;
        return item.value;
    }

    pub fn setIflaVfStats(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_STATS, val);
    }

    pub fn hasIflaVfTrust(): bool {
        return _.has(VfConsts.IFLA_VF_TRUST);
    }

    pub fn getIflaVfTrust(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_TRUST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfTrust(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_TRUST, val);
    }

    pub fn hasIflaVfIbNodeGuid(): bool {
        return _.has(VfConsts.IFLA_VF_IB_NODE_GUID);
    }

    pub fn getIflaVfIbNodeGuid(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_IB_NODE_GUID) orelse return null;
        return item.value;
    }

    pub fn setIflaVfIbNodeGuid(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_IB_NODE_GUID, val);
    }

    pub fn hasIflaVfIbPortGuid(): bool {
        return _.has(VfConsts.IFLA_VF_IB_PORT_GUID);
    }

    pub fn getIflaVfIbPortGuid(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_IB_PORT_GUID) orelse return null;
        return item.value;
    }

    pub fn setIflaVfIbPortGuid(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_IB_PORT_GUID, val);
    }

    pub fn hasIflaVfVlanList(): bool {
        return _.has(VfConsts.IFLA_VF_VLAN_LIST);
    }

    pub fn getIflaVfVlanList(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_VLAN_LIST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfVlanList(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_VLAN_LIST, val);
    }

    pub fn hasIflaVfBroadcast(): bool {
        return _.has(VfConsts.IFLA_VF_BROADCAST);
    }

    pub fn getIflaVfBroadcast(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_BROADCAST) orelse return null;
        return item.value;
    }

    pub fn setIflaVfBroadcast(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_BROADCAST, val);
    }

    pub fn hasIflaVfPort(): bool {
        return _.has(VfConsts.IFLA_VF_PORT);
    }

    pub fn getIflaVfPort(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaVfPort(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_PORT, val);
    }

    pub fn hasIflaPortVf(): bool {
        return _.has(VfConsts.IFLA_PORT_VF);
    }

    pub fn getIflaPortVf(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_VF) orelse return null;
        return item.value;
    }

    pub fn setIflaPortVf(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_VF, val);
    }

    pub fn hasIflaPortProfile(): bool {
        return _.has(VfConsts.IFLA_PORT_PROFILE);
    }

    pub fn getIflaPortProfile(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_PROFILE) orelse return null;
        return item.value;
    }

    pub fn setIflaPortProfile(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_PROFILE, val);
    }

    pub fn hasIflaPortInstanceUuid(): bool {
        return _.has(VfConsts.IFLA_PORT_INSTANCE_UUID);
    }

    pub fn getIflaPortInstanceUuid(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_INSTANCE_UUID) orelse return null;
        return item.value;
    }

    pub fn setIflaPortInstanceUuid(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_INSTANCE_UUID, val);
    }

    pub fn hasIflaPortHostUuid(): bool {
        return _.has(VfConsts.IFLA_PORT_HOST_UUID);
    }

    pub fn getIflaPortHostUuid(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_HOST_UUID) orelse return null;
        return item.value;
    }

    pub fn setIflaPortHostUuid(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_HOST_UUID, val);
    }

    pub fn hasIflaPortRequest(): bool {
        return _.has(VfConsts.IFLA_PORT_REQUEST);
    }

    pub fn getIflaPortRequest(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_REQUEST) orelse return null;
        return item.value;
    }

    pub fn setIflaPortRequest(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_REQUEST, val);
    }

    pub fn hasIflaPortResponse(): bool {
        return _.has(VfConsts.IFLA_PORT_RESPONSE);
    }

    pub fn getIflaPortResponse(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_PORT_RESPONSE) orelse return null;
        return item.value;
    }

    pub fn setIflaPortResponse(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_PORT_RESPONSE, val);
    }

    pub fn hasIflaVfVlanInfo(): bool {
        return _.has(VfConsts.IFLA_VF_VLAN_INFO);
    }

    pub fn getIflaVfVlanInfo(): ([]const u8)? {
        const item = _.find(VfConsts.IFLA_VF_VLAN_INFO) orelse return null;
        return item.value;
    }

    pub fn setIflaVfVlanInfo(*_, val: []const u8): void! {
        try _.setRaw(VfConsts.IFLA_VF_VLAN_INFO, val);
    }
}

/// Fixed-layout RTNetlink binary structure (12 bytes).
pub struct VfVlanInfo {
    vf: u32 = 0;
    vlan: u32 = 0;
    qos: u32 = 0;

    pub const WIRE_LEN: usize = 12;

    pub static fn parse(b: []const u8): VfVlanInfo! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .vlan = try readU32LeSafe(b[4..8]),
            .qos = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.vlan);
        try buf.writeU32Le(_.qos);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VfTxRate {
    vf: u32 = 0;
    rate: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VfTxRate! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .rate = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.rate);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (12 bytes).
pub struct VfRate {
    vf: u32 = 0;
    min_tx_rate: u32 = 0;
    max_tx_rate: u32 = 0;

    pub const WIRE_LEN: usize = 12;

    pub static fn parse(b: []const u8): VfRate! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .min_tx_rate = try readU32LeSafe(b[4..8]),
            .max_tx_rate = try readU32LeSafe(b[8..12]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.min_tx_rate);
        try buf.writeU32Le(_.max_tx_rate);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VfSpoofCheck {
    vf: u32 = 0;
    setting: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VfSpoofCheck! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .setting = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.setting);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VfLinkState {
    vf: u32 = 0;
    link_state: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VfLinkState! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .link_state = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.link_state);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VfTrust {
    vf: u32 = 0;
    setting: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VfTrust! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .vf = try readU32LeSafe(b[0..4]),
            .setting = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.vf);
        try buf.writeU32Le(_.setting);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
