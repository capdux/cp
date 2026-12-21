// RTNetlink Tunnel/VLAN/VXLAN/Geneve/GRE/WireGuard/MacSec link info codec part 1.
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

pub const TunnelConstsA = struct {
    pub const RTEXT_FILTER_BRVLAN: u32 = 1 << 1;
    pub const RTEXT_FILTER_BRVLAN_COMPRESSED: u32 = 1 << 2;
    pub const ARPHRD_CAN: u16 = 280;
    pub const ARPHRD_TUNNEL: u16 = 768;
    pub const ARPHRD_TUNNEL6: u16 = 769;
    pub const ARPHRD_IPGRE: u16 = 778;
    pub const ARPHRD_IP6GRE: u16 = 823;
    pub const IPV4_DEVCONF_NOXFRM: u16 = 15;
    pub const IPV4_DEVCONF_PROXY_ARP_PVLAN: u16 = 25;
    pub const IFLA_AMT_MAX_TUNNELS: u16 = 8;
    pub const IFLA_BAREUDP_PORT: u16 = 1;
    pub const IFLA_BAREUDP_ETHERTYPE: u16 = 2;
    pub const IFLA_BAREUDP_MULTIPROTO_MODE: u16 = 4;
    pub const BR_BOOLOPT_MCAST_VLAN_SNOOPING: u32 = 1 << 1;
    pub const BR_BOOLOPT_FDB_LOCAL_VLAN_0: u32 = 1 << 4;
    pub const IFLA_CAN_BITTIMING: u16 = 1;
    pub const IFLA_CAN_BITTIMING_CONST: u16 = 2;
    pub const IFLA_CAN_CLOCK: u16 = 3;
    pub const IFLA_CAN_STATE: u16 = 4;
    pub const IFLA_CAN_CTRLMODE: u16 = 5;
    pub const IFLA_CAN_RESTART_MS: u16 = 6;
    pub const IFLA_CAN_RESTART: u16 = 7;
    pub const IFLA_CAN_BERR_COUNTER: u16 = 8;
    pub const IFLA_CAN_DATA_BITTIMING: u16 = 9;
    pub const IFLA_CAN_DATA_BITTIMING_CONST: u16 = 10;
    pub const IFLA_CAN_TERMINATION: u16 = 11;
    pub const IFLA_CAN_BITRATE_MAX: u16 = 15;
    pub const IFLA_CAN_TDC: u16 = 16;
    pub const IFLA_CAN_CTRLMODE_EXT: u16 = 17;
    pub const IFLA_CAN_TDC_TDCV_MIN: u16 = 1;
    pub const IFLA_CAN_TDC_TDCV_MAX: u16 = 2;
    pub const IFLA_CAN_TDC_TDCO_MIN: u16 = 3;
    pub const IFLA_CAN_TDC_TDCO_MAX: u16 = 4;
    pub const IFLA_CAN_TDC_TDCF_MIN: u16 = 5;
    pub const IFLA_CAN_TDC_TDCF_MAX: u16 = 6;
    pub const IFLA_CAN_TDC_TDCV: u16 = 7;
    pub const IFLA_CAN_TDC_TDCO: u16 = 8;
    pub const IFLA_CAN_TDC_TDCF: u16 = 9;
    pub const IFLA_CAN_CTRLMODE_SUPPORTED: u16 = 1;
    pub const CAN_BITTIMING_LEN: usize = 32;
    pub const CAN_CTRLMODE_LOOPBACK: u32 = 0x001;
    pub const CAN_CTRLMODE_LISTENONLY: u32 = 0x002;
    pub const CAN_CTRLMODE_3_SAMPLES: u32 = 0x004;
    pub const CAN_CTRLMODE_ONE_SHOT: u32 = 0x008;
    pub const CAN_CTRLMODE_BERR_REPORTING: u32 = 0x010;
    pub const CAN_CTRLMODE_FD: u32 = 0x020;
    pub const CAN_CTRLMODE_PRESUME_ACK: u32 = 0x040;
    pub const CAN_CTRLMODE_FD_NON_ISO: u32 = 0x080;
    pub const CAN_CTRLMODE_CC_LEN8_DLC: u32 = 0x100;
    pub const CAN_CTRLMODE_TDC_AUTO: u32 = 0x200;
    pub const CAN_CTRLMODE_TDC_MANUAL: u32 = 0x400;
    pub const CAN_CTRLMODE_RESTRICTED: u32 = 0x800;
    pub const CAN_CTRLMODE_XL: u32 = 0x1000;
    pub const CAN_CTRLMODE_XL_TDC_AUTO: u32 = 0x2000;
    pub const CAN_CTRLMODE_XL_TDC_MANUAL: u32 = 0x4000;
    pub const CAN_CTRLMODE_XL_TMS: u32 = 0x8000;
    pub const CAN_CTRLMODE_LEN: usize = 8;
    pub const CAN_CLOCK_LEN: usize = 4;
    pub const CAN_BERR_COUNTER_LEN: usize = 4;
    pub const CAN_BITTIMING_CONST_LEN: usize = 48;
    pub const IFLA_GENEVE_ID: u16 = 1;
    pub const IFLA_GENEVE_REMOTE: u16 = 2;
    pub const IFLA_GENEVE_TTL: u16 = 3;
    pub const IFLA_GENEVE_TOS: u16 = 4;
    pub const IFLA_GENEVE_PORT: u16 = 5;
    pub const IFLA_GENEVE_COLLECT_METADATA: u16 = 6;
    pub const IFLA_GENEVE_REMOTE6: u16 = 7;
    pub const IFLA_GENEVE_UDP_CSUM: u16 = 8;
    pub const IFLA_GENEVE_UDP_ZERO_CSUM6_TX: u16 = 9;
    pub const IFLA_GENEVE_UDP_ZERO_CSUM6_RX: u16 = 10;
    pub const IFLA_GENEVE_LABEL: u16 = 11;
    pub const IFLA_GENEVE_TTL_INHERIT: u16 = 12;
    pub const IFLA_GENEVE_DF: u16 = 13;
    pub const IFLA_GENEVE_INNER_PROTO_INHERIT: u16 = 14;
    pub const IFLA_GENEVE_LOCAL: u16 = 17;
    pub const IFLA_GENEVE_LOCAL6: u16 = 18;
    pub const GENEVE_DF_UNSET: u8 = 0;
    pub const GENEVE_DF_SET: u8 = 1;
    pub const GENEVE_DF_INHERIT: u8 = 2;
    pub const IFLA_GTP_FD0: u16 = 1;
    pub const IFLA_GTP_FD1: u16 = 2;
    pub const IFLA_GTP_PDP_HASHSIZE: u16 = 3;
    pub const IFLA_GTP_ROLE: u16 = 4;
    pub const IFLA_GTP_CREATE_SOCKETS: u16 = 5;
    pub const IFLA_GTP_RESTART_COUNT: u16 = 6;
    pub const IFLA_GTP_LOCAL: u16 = 7;
    pub const IFLA_GTP_LOCAL6: u16 = 8;
    pub const IFLA_HSR_PORT1: u16 = 1;
    pub const IFLA_HSR_PORT2: u16 = 2;
    pub const IFLA_HSR_MULTICAST_SPEC: u16 = 3;
    pub const IFLA_HSR_SUPERVISION_ADDR: u16 = 4;
    pub const IFLA_HSR_SEQ_NR: u16 = 5;
    pub const IFLA_HSR_VERSION: u16 = 6;
    pub const IFLA_HSR_PROTOCOL: u16 = 7;
    pub const IFLA_HSR_INTERLINK: u16 = 8;
    pub const HSR_PROTOCOL_HSR: u8 = 0;

    pub fn nameOf(val: u32): []const u8 {
        return switch (val) {
            RTEXT_FILTER_BRVLAN => "RTEXT_FILTER_BRVLAN",
            RTEXT_FILTER_BRVLAN_COMPRESSED => "RTEXT_FILTER_BRVLAN_COMPRESSED",
            BR_BOOLOPT_FDB_LOCAL_VLAN_0 => "BR_BOOLOPT_FDB_LOCAL_VLAN_0",
            CAN_CTRLMODE_LOOPBACK => "CAN_CTRLMODE_LOOPBACK",
            CAN_CTRLMODE_ONE_SHOT => "CAN_CTRLMODE_ONE_SHOT",
            CAN_CTRLMODE_FD => "CAN_CTRLMODE_FD",
            CAN_CTRLMODE_PRESUME_ACK => "CAN_CTRLMODE_PRESUME_ACK",
            CAN_CTRLMODE_FD_NON_ISO => "CAN_CTRLMODE_FD_NON_ISO",
            CAN_CTRLMODE_CC_LEN8_DLC => "CAN_CTRLMODE_CC_LEN8_DLC",
            CAN_CTRLMODE_TDC_AUTO => "CAN_CTRLMODE_TDC_AUTO",
            CAN_CTRLMODE_TDC_MANUAL => "CAN_CTRLMODE_TDC_MANUAL",
            CAN_CTRLMODE_RESTRICTED => "CAN_CTRLMODE_RESTRICTED",
            CAN_CTRLMODE_XL => "CAN_CTRLMODE_XL",
            CAN_CTRLMODE_XL_TDC_AUTO => "CAN_CTRLMODE_XL_TDC_AUTO",
            CAN_CTRLMODE_XL_TDC_MANUAL => "CAN_CTRLMODE_XL_TDC_MANUAL",
            CAN_CTRLMODE_XL_TMS => "CAN_CTRLMODE_XL_TMS",
            else => "UNKNOWN",
        };
    }

    pub fn isKnown(val: u32): bool {
        return switch (val) {
            RTEXT_FILTER_BRVLAN => true,
            RTEXT_FILTER_BRVLAN_COMPRESSED => true,
            BR_BOOLOPT_FDB_LOCAL_VLAN_0 => true,
            CAN_CTRLMODE_LOOPBACK => true,
            CAN_CTRLMODE_ONE_SHOT => true,
            CAN_CTRLMODE_FD => true,
            CAN_CTRLMODE_PRESUME_ACK => true,
            CAN_CTRLMODE_FD_NON_ISO => true,
            CAN_CTRLMODE_CC_LEN8_DLC => true,
            CAN_CTRLMODE_TDC_AUTO => true,
            CAN_CTRLMODE_TDC_MANUAL => true,
            CAN_CTRLMODE_RESTRICTED => true,
            CAN_CTRLMODE_XL => true,
            CAN_CTRLMODE_XL_TDC_AUTO => true,
            CAN_CTRLMODE_XL_TDC_MANUAL => true,
            CAN_CTRLMODE_XL_TMS => true,
            else => false,
        };
    }

    pub fn count(): usize {
        return 96;
    }
};

/// Typed RTNetlink NLA codec for TunnelInfoCodecA attributes.
pub struct TunnelInfoCodecA {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(RawRouteNla);

    pub static fn init(allocator: std.mem.Allocator): TunnelInfoCodecA {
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

    pub static fn parse(allocator: std.mem.Allocator, payload: []const u8): TunnelInfoCodecA! {
        const items = try parseRawNlas(allocator, payload);
        return .{ .allocator = allocator, .items = items };
    }

    pub fn hasArphrdCan(): bool {
        return _.has(TunnelConstsA.ARPHRD_CAN);
    }

    pub fn getArphrdCan(): ([]const u8)? {
        const item = _.find(TunnelConstsA.ARPHRD_CAN) orelse return null;
        return item.value;
    }

    pub fn setArphrdCan(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.ARPHRD_CAN, val);
    }

    pub fn hasArphrdTunnel(): bool {
        return _.has(TunnelConstsA.ARPHRD_TUNNEL);
    }

    pub fn getArphrdTunnel(): ([]const u8)? {
        const item = _.find(TunnelConstsA.ARPHRD_TUNNEL) orelse return null;
        return item.value;
    }

    pub fn setArphrdTunnel(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.ARPHRD_TUNNEL, val);
    }

    pub fn hasArphrdTunnel6(): bool {
        return _.has(TunnelConstsA.ARPHRD_TUNNEL6);
    }

    pub fn getArphrdTunnel6(): ([]const u8)? {
        const item = _.find(TunnelConstsA.ARPHRD_TUNNEL6) orelse return null;
        return item.value;
    }

    pub fn setArphrdTunnel6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.ARPHRD_TUNNEL6, val);
    }

    pub fn hasArphrdIpgre(): bool {
        return _.has(TunnelConstsA.ARPHRD_IPGRE);
    }

    pub fn getArphrdIpgre(): ([]const u8)? {
        const item = _.find(TunnelConstsA.ARPHRD_IPGRE) orelse return null;
        return item.value;
    }

    pub fn setArphrdIpgre(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.ARPHRD_IPGRE, val);
    }

    pub fn hasArphrdIp6gre(): bool {
        return _.has(TunnelConstsA.ARPHRD_IP6GRE);
    }

    pub fn getArphrdIp6gre(): ([]const u8)? {
        const item = _.find(TunnelConstsA.ARPHRD_IP6GRE) orelse return null;
        return item.value;
    }

    pub fn setArphrdIp6gre(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.ARPHRD_IP6GRE, val);
    }

    pub fn hasIpv4DevconfNoxfrm(): bool {
        return _.has(TunnelConstsA.IPV4_DEVCONF_NOXFRM);
    }

    pub fn getIpv4DevconfNoxfrm(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IPV4_DEVCONF_NOXFRM) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfNoxfrm(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IPV4_DEVCONF_NOXFRM, val);
    }

    pub fn hasIpv4DevconfProxyArpPvlan(): bool {
        return _.has(TunnelConstsA.IPV4_DEVCONF_PROXY_ARP_PVLAN);
    }

    pub fn getIpv4DevconfProxyArpPvlan(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IPV4_DEVCONF_PROXY_ARP_PVLAN) orelse return null;
        return item.value;
    }

    pub fn setIpv4DevconfProxyArpPvlan(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IPV4_DEVCONF_PROXY_ARP_PVLAN, val);
    }

    pub fn hasIflaAmtMaxTunnels(): bool {
        return _.has(TunnelConstsA.IFLA_AMT_MAX_TUNNELS);
    }

    pub fn getIflaAmtMaxTunnels(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_AMT_MAX_TUNNELS) orelse return null;
        return item.value;
    }

    pub fn setIflaAmtMaxTunnels(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_AMT_MAX_TUNNELS, val);
    }

    pub fn hasIflaBareudpPort(): bool {
        return _.has(TunnelConstsA.IFLA_BAREUDP_PORT);
    }

    pub fn getIflaBareudpPort(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_BAREUDP_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaBareudpPort(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_BAREUDP_PORT, val);
    }

    pub fn hasIflaBareudpEthertype(): bool {
        return _.has(TunnelConstsA.IFLA_BAREUDP_ETHERTYPE);
    }

    pub fn getIflaBareudpEthertype(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_BAREUDP_ETHERTYPE) orelse return null;
        return item.value;
    }

    pub fn setIflaBareudpEthertype(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_BAREUDP_ETHERTYPE, val);
    }

    pub fn hasIflaBareudpMultiprotoMode(): bool {
        return _.has(TunnelConstsA.IFLA_BAREUDP_MULTIPROTO_MODE);
    }

    pub fn getIflaBareudpMultiprotoMode(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_BAREUDP_MULTIPROTO_MODE) orelse return null;
        return item.value;
    }

    pub fn setIflaBareudpMultiprotoMode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_BAREUDP_MULTIPROTO_MODE, val);
    }

    pub fn hasIflaCanBittiming(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_BITTIMING);
    }

    pub fn getIflaCanBittiming(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_BITTIMING) orelse return null;
        return item.value;
    }

    pub fn setIflaCanBittiming(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_BITTIMING, val);
    }

    pub fn hasIflaCanBittimingConst(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_BITTIMING_CONST);
    }

    pub fn getIflaCanBittimingConst(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_BITTIMING_CONST) orelse return null;
        return item.value;
    }

    pub fn setIflaCanBittimingConst(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_BITTIMING_CONST, val);
    }

    pub fn hasIflaCanClock(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_CLOCK);
    }

    pub fn getIflaCanClock(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_CLOCK) orelse return null;
        return item.value;
    }

    pub fn setIflaCanClock(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_CLOCK, val);
    }

    pub fn hasIflaCanState(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_STATE);
    }

    pub fn getIflaCanState(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_STATE) orelse return null;
        return item.value;
    }

    pub fn setIflaCanState(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_STATE, val);
    }

    pub fn hasIflaCanCtrlmode(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_CTRLMODE);
    }

    pub fn getIflaCanCtrlmode(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_CTRLMODE) orelse return null;
        return item.value;
    }

    pub fn setIflaCanCtrlmode(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_CTRLMODE, val);
    }

    pub fn hasIflaCanRestartMs(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_RESTART_MS);
    }

    pub fn getIflaCanRestartMs(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_RESTART_MS) orelse return null;
        return item.value;
    }

    pub fn setIflaCanRestartMs(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_RESTART_MS, val);
    }

    pub fn hasIflaCanRestart(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_RESTART);
    }

    pub fn getIflaCanRestart(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_RESTART) orelse return null;
        return item.value;
    }

    pub fn setIflaCanRestart(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_RESTART, val);
    }

    pub fn hasIflaCanBerrCounter(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_BERR_COUNTER);
    }

    pub fn getIflaCanBerrCounter(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_BERR_COUNTER) orelse return null;
        return item.value;
    }

    pub fn setIflaCanBerrCounter(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_BERR_COUNTER, val);
    }

    pub fn hasIflaCanDataBittiming(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_DATA_BITTIMING);
    }

    pub fn getIflaCanDataBittiming(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_DATA_BITTIMING) orelse return null;
        return item.value;
    }

    pub fn setIflaCanDataBittiming(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_DATA_BITTIMING, val);
    }

    pub fn hasIflaCanDataBittimingConst(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_DATA_BITTIMING_CONST);
    }

    pub fn getIflaCanDataBittimingConst(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_DATA_BITTIMING_CONST) orelse return null;
        return item.value;
    }

    pub fn setIflaCanDataBittimingConst(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_DATA_BITTIMING_CONST, val);
    }

    pub fn hasIflaCanTermination(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TERMINATION);
    }

    pub fn getIflaCanTermination(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TERMINATION) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTermination(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TERMINATION, val);
    }

    pub fn hasIflaCanBitrateMax(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_BITRATE_MAX);
    }

    pub fn getIflaCanBitrateMax(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_BITRATE_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaCanBitrateMax(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_BITRATE_MAX, val);
    }

    pub fn hasIflaCanTdc(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC);
    }

    pub fn getIflaCanTdc(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdc(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC, val);
    }

    pub fn hasIflaCanCtrlmodeExt(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_CTRLMODE_EXT);
    }

    pub fn getIflaCanCtrlmodeExt(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_CTRLMODE_EXT) orelse return null;
        return item.value;
    }

    pub fn setIflaCanCtrlmodeExt(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_CTRLMODE_EXT, val);
    }

    pub fn hasIflaCanTdcTdcvMin(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCV_MIN);
    }

    pub fn getIflaCanTdcTdcvMin(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCV_MIN) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcvMin(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCV_MIN, val);
    }

    pub fn hasIflaCanTdcTdcvMax(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCV_MAX);
    }

    pub fn getIflaCanTdcTdcvMax(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCV_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcvMax(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCV_MAX, val);
    }

    pub fn hasIflaCanTdcTdcoMin(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCO_MIN);
    }

    pub fn getIflaCanTdcTdcoMin(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCO_MIN) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcoMin(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCO_MIN, val);
    }

    pub fn hasIflaCanTdcTdcoMax(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCO_MAX);
    }

    pub fn getIflaCanTdcTdcoMax(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCO_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcoMax(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCO_MAX, val);
    }

    pub fn hasIflaCanTdcTdcfMin(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCF_MIN);
    }

    pub fn getIflaCanTdcTdcfMin(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCF_MIN) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcfMin(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCF_MIN, val);
    }

    pub fn hasIflaCanTdcTdcfMax(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCF_MAX);
    }

    pub fn getIflaCanTdcTdcfMax(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCF_MAX) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcfMax(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCF_MAX, val);
    }

    pub fn hasIflaCanTdcTdcv(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCV);
    }

    pub fn getIflaCanTdcTdcv(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCV) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcv(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCV, val);
    }

    pub fn hasIflaCanTdcTdco(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCO);
    }

    pub fn getIflaCanTdcTdco(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCO) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdco(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCO, val);
    }

    pub fn hasIflaCanTdcTdcf(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_TDC_TDCF);
    }

    pub fn getIflaCanTdcTdcf(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_TDC_TDCF) orelse return null;
        return item.value;
    }

    pub fn setIflaCanTdcTdcf(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_TDC_TDCF, val);
    }

    pub fn hasIflaCanCtrlmodeSupported(): bool {
        return _.has(TunnelConstsA.IFLA_CAN_CTRLMODE_SUPPORTED);
    }

    pub fn getIflaCanCtrlmodeSupported(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_CAN_CTRLMODE_SUPPORTED) orelse return null;
        return item.value;
    }

    pub fn setIflaCanCtrlmodeSupported(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_CAN_CTRLMODE_SUPPORTED, val);
    }

    pub fn hasIflaGeneveId(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_ID);
    }

    pub fn getIflaGeneveId(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_ID) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveId(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_ID, val);
    }

    pub fn hasIflaGeneveRemote(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_REMOTE);
    }

    pub fn getIflaGeneveRemote(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_REMOTE) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveRemote(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_REMOTE, val);
    }

    pub fn hasIflaGeneveTtl(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_TTL);
    }

    pub fn getIflaGeneveTtl(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_TTL) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveTtl(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_TTL, val);
    }

    pub fn hasIflaGeneveTos(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_TOS);
    }

    pub fn getIflaGeneveTos(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_TOS) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveTos(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_TOS, val);
    }

    pub fn hasIflaGenevePort(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_PORT);
    }

    pub fn getIflaGenevePort(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_PORT) orelse return null;
        return item.value;
    }

    pub fn setIflaGenevePort(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_PORT, val);
    }

    pub fn hasIflaGeneveCollectMetadata(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_COLLECT_METADATA);
    }

    pub fn getIflaGeneveCollectMetadata(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_COLLECT_METADATA) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveCollectMetadata(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_COLLECT_METADATA, val);
    }

    pub fn hasIflaGeneveRemote6(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_REMOTE6);
    }

    pub fn getIflaGeneveRemote6(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_REMOTE6) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveRemote6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_REMOTE6, val);
    }

    pub fn hasIflaGeneveUdpCsum(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_UDP_CSUM);
    }

    pub fn getIflaGeneveUdpCsum(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_UDP_CSUM) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveUdpCsum(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_UDP_CSUM, val);
    }

    pub fn hasIflaGeneveUdpZeroCsum6Tx(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_TX);
    }

    pub fn getIflaGeneveUdpZeroCsum6Tx(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_TX) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveUdpZeroCsum6Tx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_TX, val);
    }

    pub fn hasIflaGeneveUdpZeroCsum6Rx(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_RX);
    }

    pub fn getIflaGeneveUdpZeroCsum6Rx(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_RX) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveUdpZeroCsum6Rx(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_UDP_ZERO_CSUM6_RX, val);
    }

    pub fn hasIflaGeneveLabel(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_LABEL);
    }

    pub fn getIflaGeneveLabel(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_LABEL) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveLabel(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_LABEL, val);
    }

    pub fn hasIflaGeneveTtlInherit(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_TTL_INHERIT);
    }

    pub fn getIflaGeneveTtlInherit(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_TTL_INHERIT) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveTtlInherit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_TTL_INHERIT, val);
    }

    pub fn hasIflaGeneveDf(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_DF);
    }

    pub fn getIflaGeneveDf(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_DF) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveDf(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_DF, val);
    }

    pub fn hasIflaGeneveInnerProtoInherit(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_INNER_PROTO_INHERIT);
    }

    pub fn getIflaGeneveInnerProtoInherit(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_INNER_PROTO_INHERIT) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveInnerProtoInherit(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_INNER_PROTO_INHERIT, val);
    }

    pub fn hasIflaGeneveLocal(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_LOCAL);
    }

    pub fn getIflaGeneveLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_LOCAL, val);
    }

    pub fn hasIflaGeneveLocal6(): bool {
        return _.has(TunnelConstsA.IFLA_GENEVE_LOCAL6);
    }

    pub fn getIflaGeneveLocal6(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GENEVE_LOCAL6) orelse return null;
        return item.value;
    }

    pub fn setIflaGeneveLocal6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GENEVE_LOCAL6, val);
    }

    pub fn hasIflaGtpFd0(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_FD0);
    }

    pub fn getIflaGtpFd0(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_FD0) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpFd0(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_FD0, val);
    }

    pub fn hasIflaGtpFd1(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_FD1);
    }

    pub fn getIflaGtpFd1(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_FD1) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpFd1(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_FD1, val);
    }

    pub fn hasIflaGtpPdpHashsize(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_PDP_HASHSIZE);
    }

    pub fn getIflaGtpPdpHashsize(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_PDP_HASHSIZE) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpPdpHashsize(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_PDP_HASHSIZE, val);
    }

    pub fn hasIflaGtpRole(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_ROLE);
    }

    pub fn getIflaGtpRole(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_ROLE) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpRole(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_ROLE, val);
    }

    pub fn hasIflaGtpCreateSockets(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_CREATE_SOCKETS);
    }

    pub fn getIflaGtpCreateSockets(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_CREATE_SOCKETS) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpCreateSockets(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_CREATE_SOCKETS, val);
    }

    pub fn hasIflaGtpRestartCount(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_RESTART_COUNT);
    }

    pub fn getIflaGtpRestartCount(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_RESTART_COUNT) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpRestartCount(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_RESTART_COUNT, val);
    }

    pub fn hasIflaGtpLocal(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_LOCAL);
    }

    pub fn getIflaGtpLocal(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_LOCAL) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpLocal(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_LOCAL, val);
    }

    pub fn hasIflaGtpLocal6(): bool {
        return _.has(TunnelConstsA.IFLA_GTP_LOCAL6);
    }

    pub fn getIflaGtpLocal6(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_GTP_LOCAL6) orelse return null;
        return item.value;
    }

    pub fn setIflaGtpLocal6(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_GTP_LOCAL6, val);
    }

    pub fn hasIflaHsrPort1(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_PORT1);
    }

    pub fn getIflaHsrPort1(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_PORT1) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrPort1(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_PORT1, val);
    }

    pub fn hasIflaHsrPort2(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_PORT2);
    }

    pub fn getIflaHsrPort2(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_PORT2) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrPort2(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_PORT2, val);
    }

    pub fn hasIflaHsrMulticastSpec(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_MULTICAST_SPEC);
    }

    pub fn getIflaHsrMulticastSpec(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_MULTICAST_SPEC) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrMulticastSpec(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_MULTICAST_SPEC, val);
    }

    pub fn hasIflaHsrSupervisionAddr(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_SUPERVISION_ADDR);
    }

    pub fn getIflaHsrSupervisionAddr(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_SUPERVISION_ADDR) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrSupervisionAddr(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_SUPERVISION_ADDR, val);
    }

    pub fn hasIflaHsrSeqNr(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_SEQ_NR);
    }

    pub fn getIflaHsrSeqNr(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_SEQ_NR) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrSeqNr(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_SEQ_NR, val);
    }

    pub fn hasIflaHsrVersion(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_VERSION);
    }

    pub fn getIflaHsrVersion(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_VERSION) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrVersion(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_VERSION, val);
    }

    pub fn hasIflaHsrProtocol(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_PROTOCOL);
    }

    pub fn getIflaHsrProtocol(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_PROTOCOL) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrProtocol(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_PROTOCOL, val);
    }

    pub fn hasIflaHsrInterlink(): bool {
        return _.has(TunnelConstsA.IFLA_HSR_INTERLINK);
    }

    pub fn getIflaHsrInterlink(): ([]const u8)? {
        const item = _.find(TunnelConstsA.IFLA_HSR_INTERLINK) orelse return null;
        return item.value;
    }

    pub fn setIflaHsrInterlink(*_, val: []const u8): void! {
        try _.setRaw(TunnelConstsA.IFLA_HSR_INTERLINK, val);
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VlanFlags {
    flags: u32 = 0;
    mask: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VlanFlags! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .flags = try readU32LeSafe(b[0..4]),
            .mask = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.flags);
        try buf.writeU32Le(_.mask);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}

/// Fixed-layout RTNetlink binary structure (8 bytes).
pub struct VlanQosMapping {
    from_prio: u32 = 0;
    to_prio: u32 = 0;

    pub const WIRE_LEN: usize = 8;

    pub static fn parse(b: []const u8): VlanQosMapping! {
        if (b.len < WIRE_LEN) return RouteDecodeErr.BufferTooSmall;
        return .{
            .from_prio = try readU32LeSafe(b[0..4]),
            .to_prio = try readU32LeSafe(b[4..8]),
        };
    }

    pub fn emit(buf: *RouteWireBuf): void! {
        try buf.writeU32Le(_.from_prio);
        try buf.writeU32Le(_.to_prio);
    }

    pub fn toBytes(allocator: std.mem.Allocator): ([]u8)! {
        let buf = RouteWireBuf.init(allocator);
        errdefer buf.deinit();
        try _.emit(&buf);
        return buf.toOwnedSlice();
    }
}
